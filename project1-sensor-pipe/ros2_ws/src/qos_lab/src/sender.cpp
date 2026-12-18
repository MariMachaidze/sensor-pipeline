// Sends `count` numbered messages of `size_bytes` at `rate_hz`, then quits.
#include <chrono>
#include <cstdio>
#include <memory>
#include <thread>

#include "rclcpp/rclcpp.hpp"
#include "robot_msgs/msg/ping.hpp"

using namespace std::chrono_literals;
using robot_msgs::msg::Ping;

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    auto node = std::make_shared<rclcpp::Node>("sender");
    const bool reliable = node->declare_parameter("reliable", true);
    const int size = node->declare_parameter("size_bytes", 100);
    const int count = node->declare_parameter("count", 100);
    const double rate_hz = node->declare_parameter("rate_hz", 20.0);
    const int depth = node->declare_parameter("depth", 10);
    // Warm-up: time for the RECEIVER to also discover us. It throws away letters from senders
    // it hasn't met yet, and on a lossy network its "hello" messages can take seconds to arrive.
    const double warmup_s = node->declare_parameter("warmup_s", 3.0);

    // QoS = the delivery rules. Keep the last `depth` messages; reliable or best effort.
    // Reliable can only resend a message while it is still among those last `depth`.
    rclcpp::QoS qos(static_cast<std::size_t>(depth));
    if (reliable) qos.reliable(); else qos.best_effort();
    auto pub = node->create_publisher<Ping>("ping", qos);

    // Wait until a receiver with matching rules has been found (at most 10 s).
    const auto give_up = std::chrono::steady_clock::now() + 10s;
    while (pub->get_subscription_count() == 0 && std::chrono::steady_clock::now() < give_up)
        std::this_thread::sleep_for(100ms);
    std::printf("sender: %s, depth %d, %d bytes, matching receivers: %zu\n",
                reliable ? "reliable" : "best effort", depth, size, pub->get_subscription_count());
    std::fflush(stdout);
    std::this_thread::sleep_for(std::chrono::duration<double>(warmup_s));

    Ping msg;
    msg.payload.resize(static_cast<std::size_t>(size));
    const auto period = std::chrono::duration<double>(1.0 / rate_hz);
    auto next = std::chrono::steady_clock::now();
    for (int i = 1; i <= count; ++i) {
        msg.number = static_cast<uint32_t>(i);
        msg.sent = node->now();
        pub->publish(msg);
        next += std::chrono::duration_cast<std::chrono::steady_clock::duration>(period);
        std::this_thread::sleep_until(next);
    }

    // Reliable: don't quit while messages still wait to be confirmed (at most 10 s).
    if (reliable && !pub->wait_for_all_acked(10s))
        std::printf("sender: some messages were never confirmed\n");
    rclcpp::shutdown();
}
