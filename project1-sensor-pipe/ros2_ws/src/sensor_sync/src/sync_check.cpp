// Day 2 step 11: pairs each camera picture with the IMU reading taken at (almost) the same moment.
// It pairs by the time WRITTEN IN each message (header.stamp = when it was measured), never by
// when the message arrived. At the end it prints how many pairs it made and how close they are.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
#include <numeric>
#include <string>
#include <vector>

#include "message_filters/subscriber.h"
#include "message_filters/sync_policies/approximate_time.h"
#include "message_filters/sync_policies/exact_time.h"
#include "message_filters/synchronizer.h"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/image.hpp"
#include "sensor_msgs/msg/imu.hpp"

using sensor_msgs::msg::Image;
using sensor_msgs::msg::Imu;
// The two matching rules. <Image, Imu> = "pairs of one picture and one IMU reading".
using Exact = message_filters::sync_policies::ExactTime<Image, Imu>;
using Approximate = message_filters::sync_policies::ApproximateTime<Image, Imu>;
using namespace std::chrono_literals;

namespace {
double ms_between(const rclcpp::Time& a, const rclcpp::Time& b) { return (a - b).seconds() * 1000.0; }

std::string min_avg_max(const std::vector<double>& v) {
    if (v.empty()) return "none";
    char text[80];
    std::snprintf(text, sizeof text, "%.1f to %.1f ms (average %.1f)", *std::min_element(v.begin(), v.end()),
                  *std::max_element(v.begin(), v.end()), std::accumulate(v.begin(), v.end(), 0.0) / v.size());
    return text;
}
}  // namespace

class SyncCheck : public rclcpp::Node {
public:
    SyncCheck() : Node("sync_check") {
        const auto camera_topic = declare_parameter("camera_topic", std::string("d455_1_rgb_image"));
        const auto imu_topic = declare_parameter("imu_topic", std::string("d455_1_imu"));
        policy_ = declare_parameter("policy", std::string("approximate"));   // or "exact"
        tolerance_ms_ = declare_parameter("tolerance_ms", 10);               // never pair further apart
        quiet_s_ = declare_parameter("quiet_s", 3.0);                       // stop after this much silence
        csv_ = declare_parameter("csv", std::string(""));                    // every pair, for later

        // message_filters subscribers: normal subscribers that can ALSO feed the matcher.
        // Default QoS = reliable, keep the last 10 (step 5: big messages need reliable).
        camera_.subscribe(this, camera_topic, rmw_qos_profile_default);
        imu_.subscribe(this, imu_topic, rmw_qos_profile_default);
        // See EVERY message too (not only the paired ones): count them and how old they are on arrival.
        camera_.registerCallback(std::bind(&SyncCheck::arrived<Image>, this, std::placeholders::_1, &picture_ages_));
        imu_.registerCallback(std::bind(&SyncCheck::arrived<Imu>, this, std::placeholders::_1, &imu_ages_));

        // The matcher. Waiting room = the last 10 messages of each topic.
        const auto paired = std::bind(&SyncCheck::paired, this, std::placeholders::_1, std::placeholders::_2);
        if (policy_ == "exact") {
            exact_ = std::make_unique<message_filters::Synchronizer<Exact>>(Exact(10), camera_, imu_);
            exact_->registerCallback(paired);
        } else {
            approximate_ = std::make_unique<message_filters::Synchronizer<Approximate>>(Approximate(10), camera_, imu_);
            approximate_->setMaxIntervalDuration(rclcpp::Duration::from_seconds(tolerance_ms_ / 1000.0));
            approximate_->registerCallback(paired);
        }

        // Finish when the recording is over: nothing new for quiet_s (or nothing at all for 60 s).
        last_ = std::chrono::steady_clock::now();
        check_ = create_wall_timer(500ms, [this] {
            const auto silent = std::chrono::steady_clock::now() - last_;
            const bool any = !picture_ages_.empty() || !imu_ages_.empty();
            if (silent > (any ? std::chrono::duration<double>(quiet_s_) : std::chrono::duration<double>(60))) finish();
        });
    }

private:
    // Every single message comes here first. Age on arrival = now - the time written in it.
    template <class M>
    void arrived(const std::shared_ptr<const M>& msg, std::vector<double>* ages) {
        last_ = std::chrono::steady_clock::now();
        const rclcpp::Time now = this->now();
        if (now.nanoseconds() == 0) { ages->push_back(NAN); return; }    // replay clock not running yet
        ages->push_back(ms_between(now, msg->header.stamp));
    }

    // The matcher calls this with one picture and one IMU reading it decided belong together.
    void paired(const Image::ConstSharedPtr& picture, const Imu::ConstSharedPtr& imu) {
        const rclcpp::Time p(picture->header.stamp), i(imu->header.stamp);
        gaps_ms_.push_back(std::abs(ms_between(p, i)));
        rows_.push_back({p.seconds(), i.seconds(), gaps_ms_.back()});
    }

    void finish() {
        if (done_) return;
        done_ = true;
        auto known = [](std::vector<double> v) { v.erase(std::remove_if(v.begin(), v.end(), [](double x) { return std::isnan(x); }), v.end()); return v; };
        const std::string rule = policy_ == "exact" ? std::string("exact") : "approximate, tolerance " + std::to_string(tolerance_ms_) + " ms";
        std::printf("RESULT %s: pictures %zu, IMU readings %zu, PAIRS %zu\n", rule.c_str(), picture_ages_.size(),
                    imu_ages_.size(), gaps_ms_.size());
        std::printf("RESULT   gap inside a pair: %s\n", min_avg_max(gaps_ms_).c_str());
        std::printf("RESULT   age on arrival:    pictures %s\n", min_avg_max(known(picture_ages_)).c_str());
        std::printf("RESULT                      IMU      %s\n", min_avg_max(known(imu_ages_)).c_str());
        std::fflush(stdout);
        if (!csv_.empty()) {
            std::ofstream out(csv_);
            out << "picture_stamp_s,imu_stamp_s,gap_ms\n";
            out.precision(15);
            for (const auto& r : rows_) out << r[0] << ',' << r[1] << ',' << r[2] << '\n';
        }
        rclcpp::shutdown();
    }

    message_filters::Subscriber<Image> camera_;
    message_filters::Subscriber<Imu> imu_;
    std::unique_ptr<message_filters::Synchronizer<Exact>> exact_;
    std::unique_ptr<message_filters::Synchronizer<Approximate>> approximate_;
    rclcpp::TimerBase::SharedPtr check_;
    std::string policy_, csv_;
    int64_t tolerance_ms_ = 10;
    double quiet_s_ = 3;
    std::vector<double> picture_ages_, imu_ages_, gaps_ms_;
    std::vector<std::array<double, 3>> rows_;
    std::chrono::steady_clock::time_point last_;
    bool done_ = false;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<SyncCheck>());
    rclcpp::shutdown();
}
