// Day 2 step 12: a fast sensor. Sends `count` numbered, time-stamped messages at `rate_hz`, then quits.
// It also times itself: taking LONGER than planned means a slow consumer held it back (backpressure).
#include <chrono>
#include <cstdio>
#include <memory>
#include <thread>

#include "rclcpp/rclcpp.hpp"
#include "robot_msgs/msg/ping.hpp"

using namespace std::chrono_literals;
using robot_msgs::msg::Ping;
using Clock = std::chrono::steady_clock;

// The delivery rules, the SAME on both sides: reliable or best effort; keep the last `depth` or keep all.
rclcpp::QoS make_qos(bool reliable, bool keep_all, int depth) {
    rclcpp::QoS qos = keep_all ? rclcpp::QoS(rclcpp::KeepAll()) : rclcpp::QoS(static_cast<std::size_t>(depth));
    if (reliable) qos.reliable(); else qos.best_effort();
    return qos;
}

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    auto node = std::make_shared<rclcpp::Node>("producer");
    const double rate_hz = node->declare_parameter("rate_hz", 100.0);
    const int count = node->declare_parameter("count", 500);
    const bool reliable = node->declare_parameter("reliable", true);
    const bool keep_all = node->declare_parameter("keep_all", false);
    const int depth = node->declare_parameter("depth", 10);
    auto pub = node->create_publisher<Ping>("ping", make_qos(reliable, keep_all, depth));

    // Wait for the consumer (at most 10 s), then 2 s more so it has surely found us too (step 7).
    const auto give_up = Clock::now() + 10s;
    while (pub->get_subscription_count() == 0 && Clock::now() < give_up) std::this_thread::sleep_for(50ms);
    std::this_thread::sleep_for(2s);

    Ping msg;
    msg.payload.resize(1000);
    const auto period = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / rate_hz));
    const auto start = Clock::now();
    auto next = start;
    for (int i = 1; i <= count; ++i) {
        msg.number = static_cast<uint32_t>(i);
        msg.sent = node->now();
        pub->publish(msg);                   // with backpressure, THIS is where we would get stuck
        next += period;
        std::this_thread::sleep_until(next);
    }
    const double took = std::chrono::duration<double>(Clock::now() - start).count();
    std::printf("PRODUCER sending took %.1f s (planned %.1f s)\n", took, count / rate_hz);
    std::fflush(stdout);
    if (reliable) pub->wait_for_all_acked(60s);   // don't quit while messages are still on their way
    rclcpp::shutdown();
}
