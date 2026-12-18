// A stopwatch for discovery: how long until we find the step 3 talker, and get its first message?
#include <chrono>
#include <cstdio>
#include <memory>
#include <optional>

#include "rclcpp/rclcpp.hpp"
#include "rmw/rmw.h"
#include "std_msgs/msg/float64.hpp"

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

int main(int argc, char** argv) {
    const auto start = Clock::now();   // start the stopwatch first: setting up ROS already begins discovery
    rclcpp::init(argc, argv);
    auto node = std::make_shared<rclcpp::Node>("find_timer");
    const auto timeout = std::chrono::duration<double>(node->declare_parameter("timeout_s", 10.0));
    auto ms_since_start = [&] { return std::chrono::duration<double, std::milli>(Clock::now() - start).count(); };

    std::optional<double> found_ms, first_message_ms;
    auto sub = node->create_subscription<std_msgs::msg::Float64>(
        "distance", 10, [&](const std_msgs::msg::Float64&) {
            if (!first_message_ms) first_message_ms = ms_since_start();
        });

    rclcpp::executors::SingleThreadedExecutor executor;
    executor.add_node(node);
    while (rclcpp::ok() && !first_message_ms && Clock::now() - start < timeout) {
        executor.spin_once(5ms);   // run the callback if a message came
        if (!found_ms && sub->get_publisher_count() > 0) found_ms = ms_since_start();
    }

    // Which DDS is this program using? Set by the RMW_IMPLEMENTATION variable.
    std::printf("RESULT %-18s ", rmw_get_implementation_identifier());
    if (found_ms && first_message_ms)
        std::printf("found the talker after %6.0f ms, first message after %6.0f ms\n", *found_ms, *first_message_ms);
    else if (found_ms)
        std::printf("found the talker after %6.0f ms, but NO message in %.0f s\n", *found_ms, timeout.count());
    else
        std::printf("did NOT find the talker in %.0f s\n", timeout.count());
    rclcpp::shutdown();
}
