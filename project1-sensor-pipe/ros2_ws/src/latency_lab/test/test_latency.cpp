// Day 2 step 10 tests: the math, and proof that zero-copy really passes the SAME memory.
#include <gtest/gtest.h>

#include <chrono>
#include <memory>

#include "latency_lab/stats.hpp"
#include "rclcpp/rclcpp.hpp"
#include "robot_msgs/msg/ping.hpp"

using latency_lab::summarize;
using robot_msgs::msg::Ping;
using namespace std::chrono_literals;

TEST(Summary, AverageMedianWorst) {
    // One slow message (100) pulls the average up, but not the median.
    const auto s = summarize({4, 1, 3, 2, 100});
    EXPECT_EQ(s.count, 5u);
    EXPECT_DOUBLE_EQ(s.average, 22.0);
    EXPECT_DOUBLE_EQ(s.median, 3.0);
    EXPECT_DOUBLE_EQ(s.worst, 100.0);
}

TEST(Summary, NothingArrived) {
    const auto s = summarize({});
    EXPECT_EQ(s.count, 0u);
    EXPECT_DOUBLE_EQ(s.worst, 0.0);
}

// Two nodes in ONE program. Sends one 1 MB message and returns true if the receiver
// got the very same bytes in memory (same address), i.e. nothing was copied.
//   intra_process: the switch from the launch file
//   hand_over:     true = publish(std::move(unique_ptr)), false = publish(message) and keep it
class ZeroCopy : public ::testing::Test {
protected:
    static void SetUpTestSuite() { rclcpp::init(0, nullptr); }
    static void TearDownTestSuite() { rclcpp::shutdown(); }

    static bool same_memory(bool intra_process, bool hand_over) {
        const auto options = rclcpp::NodeOptions().use_intra_process_comms(intra_process);
        auto sender = std::make_shared<rclcpp::Node>("sender", options);
        auto receiver = std::make_shared<rclcpp::Node>("receiver", options);
        const void* received_at = nullptr;
        auto sub = receiver->create_subscription<Ping>(
            "ping", rclcpp::QoS(10).reliable(), [&](Ping::UniquePtr msg) { received_at = msg->payload.data(); });
        auto pub = sender->create_publisher<Ping>("ping", rclcpp::QoS(10).reliable());

        rclcpp::executors::SingleThreadedExecutor executor;
        executor.add_node(sender);
        executor.add_node(receiver);
        const auto give_up = std::chrono::steady_clock::now() + 5s;
        while (pub->get_subscription_count() + pub->get_intra_process_subscription_count() == 0 &&
               std::chrono::steady_clock::now() < give_up)
            executor.spin_some(10ms);

        auto msg = std::make_unique<Ping>();
        msg->payload.resize(1 << 20);
        const void* sent_from = msg->payload.data();
        if (hand_over) pub->publish(std::move(msg));   // "here, it's yours now"
        else pub->publish(*msg);                       // "have a look, but I'm keeping it" (msg stays alive)

        while (received_at == nullptr && std::chrono::steady_clock::now() < give_up)
            executor.spin_some(10ms);
        EXPECT_NE(received_at, nullptr) << "the message never arrived";
        return received_at == sent_from;
    }
};

TEST_F(ZeroCopy, IntraProcessAndHandOverPassesTheSameMemory) {
    EXPECT_TRUE(same_memory(true, true));
}

TEST_F(ZeroCopy, KeepingTheMessageForcesACopy) {
    EXPECT_FALSE(same_memory(true, false));
}

TEST_F(ZeroCopy, IntraProcessOffGoesThroughDdsAndCopies) {
    EXPECT_FALSE(same_memory(false, false));
}
