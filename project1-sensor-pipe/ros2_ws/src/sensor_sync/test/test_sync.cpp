// Day 2 step 11 tests: feed made-up stamps straight into the matcher (no network, no recording).
#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <random>
#include <set>
#include <vector>

#include "message_filters/sync_policies/approximate_time.h"
#include "message_filters/sync_policies/exact_time.h"
#include "message_filters/synchronizer.h"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/image.hpp"
#include "sensor_msgs/msg/imu.hpp"

using sensor_msgs::msg::Image;
using sensor_msgs::msg::Imu;
using Exact = message_filters::sync_policies::ExactTime<Image, Imu>;
using Approximate = message_filters::sync_policies::ApproximateTime<Image, Imu>;

// A picture / IMU reading stamped at `ms`. `id` = which real moment it is, to check pairs later.
std::shared_ptr<const Image> picture(double ms, int id = 0) {
    auto m = std::make_shared<Image>();
    m->header.stamp = rclcpp::Time(static_cast<int64_t>(ms * 1e6));
    m->header.frame_id = std::to_string(id);
    return m;
}
std::shared_ptr<const Imu> reading(double ms, int id = 0) {
    auto m = std::make_shared<Imu>();
    m->header.stamp = rclcpp::Time(static_cast<int64_t>(ms * 1e6));
    m->header.frame_id = std::to_string(id);
    return m;
}

struct Pair { double picture_ms, imu_ms; int picture_id, imu_id; };

// Every pair the matcher decides on goes into `out`.
template <class Sync>
void collect(Sync& sync, std::vector<Pair>* out) {
    // (message_filters wants a std::bind: it calls with 9 arguments and bind ignores the unused ones)
    auto save = [out](const std::shared_ptr<const Image>& p, const std::shared_ptr<const Imu>& i) {
        out->push_back({rclcpp::Time(p->header.stamp).seconds() * 1000, rclcpp::Time(i->header.stamp).seconds() * 1000,
                        std::stoi(p->header.frame_id), std::stoi(i->header.frame_id)});
    };
    sync.registerCallback(std::bind(save, std::placeholders::_1, std::placeholders::_2));
}

TEST(Exact, PairsOnlyIdenticalStamps) {
    message_filters::Synchronizer<Exact> sync{Exact(10)};
    std::vector<Pair> pairs;
    collect(sync, &pairs);
    // Pictures at 0, 33, 66, 100 ms. IMU at 0, 35, 66, 98 ms. Only 0 and 66 match exactly.
    for (double ms : {0.0, 33.0, 66.0, 100.0}) sync.add<0>(picture(ms));
    for (double ms : {0.0, 35.0, 66.0, 98.0}) sync.add<1>(reading(ms));
    ASSERT_EQ(pairs.size(), 2u);
    EXPECT_EQ(pairs[0].picture_ms, 0.0);
    EXPECT_EQ(pairs[1].picture_ms, 66.0);
}

// Two sensors ticking about every 33 ms, unevenly and independently (like the real recording).
class TwoSensors : public ::testing::Test {
protected:
    void feed(message_filters::Synchronizer<Approximate>& sync, double imu_clock_ahead_ms = 0) {
        std::mt19937 dice(42);                                   // same "random" numbers every run
        std::uniform_real_distribution<double> wobble(-8, 8);
        std::vector<std::pair<double, int>> events;              // (true time, +id picture / -id IMU)
        for (int k = 1; k <= 300; ++k) {
            events.push_back({k * 33.3 + wobble(dice), k});
            events.push_back({k * 33.3 + 11 + wobble(dice), -k});
        }
        std::sort(events.begin(), events.end());                 // arrive in time order
        for (auto [ms, id] : events) {
            if (id > 0) sync.add<0>(picture(ms, id));
            else sync.add<1>(reading(ms + imu_clock_ahead_ms, -id));   // a wrong clock writes a wrong stamp
        }
    }
};

TEST_F(TwoSensors, ApproximateNeverPairsFurtherThanTheTolerance) {
    message_filters::Synchronizer<Approximate> sync{Approximate(10)};
    sync.setMaxIntervalDuration(rclcpp::Duration::from_seconds(0.010));
    std::vector<Pair> pairs;
    collect(sync, &pairs);
    feed(sync);
    ASSERT_GT(pairs.size(), 100u);
    std::set<double> pictures, readings;
    for (const auto& p : pairs) {
        EXPECT_LE(std::abs(p.picture_ms - p.imu_ms), 10.0 + 1e-6);
        pictures.insert(p.picture_ms);
        readings.insert(p.imu_ms);
    }
    // Each picture and each IMU reading is used at most once.
    EXPECT_EQ(pictures.size(), pairs.size());
    EXPECT_EQ(readings.size(), pairs.size());
}

TEST_F(TwoSensors, AClockThatIsAheadFoolsTheMatcher) {
    // Same sensors, but the IMU's clock is 33 ms ahead: every IMU stamp says "33 ms later".
    message_filters::Synchronizer<Approximate> sync{Approximate(10)};
    sync.setMaxIntervalDuration(rclcpp::Duration::from_seconds(0.010));
    std::vector<Pair> pairs;
    collect(sync, &pairs);
    feed(sync, 33.3);
    ASSERT_GT(pairs.size(), 100u);
    int wrong_moment = 0;
    for (const auto& p : pairs) {
        EXPECT_LE(std::abs(p.picture_ms - p.imu_ms), 10.0 + 1e-6);    // looks fine by the stamps...
        if (p.picture_id != p.imu_id) ++wrong_moment;                 // ...but pairs different moments
    }
    EXPECT_GT(wrong_moment, static_cast<int>(pairs.size()) * 9 / 10);
}
