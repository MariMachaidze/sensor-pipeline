// Step 4's check: the driver publishes only when active.
#include <gtest/gtest.h>

#include <chrono>
#include <memory>
#include <string>

#include "lifecycle_msgs/msg/state.hpp"
#include "sensor_drivers/sensor_driver.hpp"

using namespace std::chrono_literals;
using StateId = lifecycle_msgs::msg::State;

class DriverTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() { rclcpp::init(0, nullptr); }
    static void TearDownTestSuite() { rclcpp::shutdown(); }

    static std::shared_ptr<SensorDriver> make_driver(const std::string& sensor, double rate_hz = 50.0) {
        return std::make_shared<SensorDriver>(rclcpp::NodeOptions().parameter_overrides(
            {{"sensor", sensor}, {"rate_hz", rate_hz}}));
    }
};

TEST_F(DriverTest, PublishesOnlyWhenActive) {
    auto driver = make_driver("lidar");
    auto listener = std::make_shared<rclcpp::Node>("test_listener");
    int count = 0;
    std::size_t beams = 0;
    auto sub = listener->create_subscription<sensor_msgs::msg::LaserScan>(
        "scan", 10, [&](const sensor_msgs::msg::LaserScan& msg) {
            ++count;
            beams = msg.ranges.size();
        });

    rclcpp::executors::SingleThreadedExecutor executor;
    executor.add_node(driver->get_node_base_interface());
    executor.add_node(listener);
    auto run_for = [&](std::chrono::milliseconds time) {
        const auto end = std::chrono::steady_clock::now() + time;
        while (std::chrono::steady_clock::now() < end) executor.spin_some(10ms);
    };

    driver->configure();
    run_for(500ms);
    EXPECT_EQ(count, 0) << "inactive: must be silent";

    driver->activate();
    run_for(1000ms);
    EXPECT_GT(count, 10) << "active: must publish";
    EXPECT_EQ(beams, 360u);

    driver->deactivate();
    run_for(200ms);   // let messages already on their way arrive
    count = 0;
    run_for(500ms);
    EXPECT_EQ(count, 0) << "inactive again: must be silent";
}

TEST_F(DriverTest, BadSettingsStayUnconfigured) {
    EXPECT_EQ(make_driver("banana")->configure().id(), StateId::PRIMARY_STATE_UNCONFIGURED);
    EXPECT_EQ(make_driver("lidar", 0.0)->configure().id(), StateId::PRIMARY_STATE_UNCONFIGURED);
}

TEST_F(DriverTest, CanBeCleanedUpAndUsedAgain) {
    auto driver = make_driver("imu");
    for (int i = 0; i < 2; ++i) {
        EXPECT_EQ(driver->configure().id(), StateId::PRIMARY_STATE_INACTIVE);
        EXPECT_EQ(driver->activate().id(), StateId::PRIMARY_STATE_ACTIVE);
        EXPECT_EQ(driver->deactivate().id(), StateId::PRIMARY_STATE_INACTIVE);
        EXPECT_EQ(driver->cleanup().id(), StateId::PRIMARY_STATE_UNCONFIGURED);
    }
}
