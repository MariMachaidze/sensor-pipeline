// Day 2 step 12: a SLOW consumer. Every message takes `work_ms` to handle (like a heavy detector),
// so it can handle only 1000 / work_ms messages per second. It measures how OLD each message is
// when it starts working on it, and counts how many it never got to handle.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <numeric>
#include <string>
#include <thread>
#include <vector>

#include "rclcpp/rclcpp.hpp"
#include "robot_msgs/msg/ping.hpp"

using namespace std::chrono_literals;
using robot_msgs::msg::Ping;
using Clock = std::chrono::steady_clock;

rclcpp::QoS make_qos(bool reliable, bool keep_all, int depth) {
    rclcpp::QoS qos = keep_all ? rclcpp::QoS(rclcpp::KeepAll()) : rclcpp::QoS(static_cast<std::size_t>(depth));
    if (reliable) qos.reliable(); else qos.best_effort();
    return qos;
}

class Consumer : public rclcpp::Node {
public:
    Consumer() : Node("consumer") {
        work_ = std::chrono::milliseconds(declare_parameter("work_ms", 25));
        count_ = declare_parameter("count", 500);
        const bool reliable = declare_parameter("reliable", true);
        const bool keep_all = declare_parameter("keep_all", false);
        const int depth = declare_parameter("depth", 10);
        label_ = (reliable ? std::string("reliable") : std::string("best effort")) + ", " +
                 (keep_all ? std::string("keep all") : "keep last " + std::to_string(depth));

        sub_ = create_subscription<Ping>("ping", make_qos(reliable, keep_all, depth),
                                         [this](Ping::ConstSharedPtr msg) { handle(*msg); });
        // Finish 3 s after the last message (or after 60 s if nothing ever comes).
        last_ = Clock::now();
        check_ = create_wall_timer(500ms, [this] {
            if (Clock::now() - last_ > (ages_ms_.empty() ? 60s : 3s)) finish();
        });
    }

private:
    void handle(const Ping& msg) {
        ages_ms_.push_back((now() - rclcpp::Time(msg.sent)).seconds() * 1000.0);   // age when work STARTS
        std::this_thread::sleep_for(work_);                                         // "work hard"
        last_ = Clock::now();
    }

    void finish() {
        const auto handled = static_cast<long>(ages_ms_.size());
        const double average = handled ? std::accumulate(ages_ms_.begin(), ages_ms_.end(), 0.0) / handled : 0;
        const double worst = handled ? *std::max_element(ages_ms_.begin(), ages_ms_.end()) : 0;
        std::printf("RESULT %-26s handled %3ld/%ld  dropped %3ld  age average %6.0f ms  worst %6.0f ms\n",
                    label_.c_str(), handled, count_, count_ - handled, average, worst);
        std::fflush(stdout);
        rclcpp::shutdown();
    }

    rclcpp::Subscription<Ping>::SharedPtr sub_;
    rclcpp::TimerBase::SharedPtr check_;
    std::chrono::milliseconds work_{25};
    long count_ = 500;
    std::string label_;
    std::vector<double> ages_ms_;
    Clock::time_point last_;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<Consumer>());
    rclcpp::shutdown();
}
