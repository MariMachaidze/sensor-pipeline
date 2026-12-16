#pragma once
// A sensor driver with an on/off procedure (a lifecycle node).
// The "sensor" parameter picks the Day 1 sensor: "lidar" or "imu".
#include <chrono>
#include <cmath>
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "rclcpp_lifecycle/lifecycle_node.hpp"
#include "robot/sensor.hpp"   // from Day 1
#include "sensor_msgs/msg/imu.hpp"
#include "sensor_msgs/msg/laser_scan.hpp"

class SensorDriver : public rclcpp_lifecycle::LifecycleNode {
public:
    using State = rclcpp_lifecycle::State;
    using LaserScan = sensor_msgs::msg::LaserScan;
    using Imu = sensor_msgs::msg::Imu;

    explicit SensorDriver(const rclcpp::NodeOptions& options = rclcpp::NodeOptions())
        : LifecycleNode("sensor_driver", options) {
        // Parameters: settings you can change without recompiling.
        declare_parameter("sensor", "lidar");
        declare_parameter("rate_hz", 10.0);
    }

    // unconfigured -> inactive: read the settings, get everything ready. Sends nothing yet.
    CallbackReturn on_configure(const State&) override {
        const std::string type = get_parameter("sensor").as_string();
        rate_hz_ = get_parameter("rate_hz").as_double();

        if ((type != "lidar" && type != "imu") || rate_hz_ <= 0.0) {
            RCLCPP_ERROR(get_logger(), "bad settings: sensor='%s' rate_hz=%.1f", type.c_str(), rate_hz_);
            return CallbackReturn::FAILURE;   // stay unconfigured
        }

        sensor_ = robot::make_sensor(type); 
        if (type == "lidar")
            scan_pub_ = create_publisher<LaserScan>("scan", 10);
        else
            imu_pub_ = create_publisher<Imu>("imu", 10);

        RCLCPP_INFO(get_logger(), "configured: %s at %.0f Hz", type.c_str(), rate_hz_);
        return CallbackReturn::SUCCESS;
    }

    // inactive -> active: start sending.
    CallbackReturn on_activate(const State& state) override {
        LifecycleNode::on_activate(state);   // switches the publishers on
        timer_ = create_wall_timer(std::chrono::duration<double>(1.0 / rate_hz_),
                                   [this] { read_and_publish(); });
        RCLCPP_INFO(get_logger(), "active: publishing");
        return CallbackReturn::SUCCESS;
    }

    // active -> inactive: stop sending, but stay ready.
    CallbackReturn on_deactivate(const State& state) override {
        timer_.reset();
        LifecycleNode::on_deactivate(state);   // switches the publishers off
        RCLCPP_INFO(get_logger(), "inactive: stopped publishing");
        return CallbackReturn::SUCCESS;
    }

    // inactive -> unconfigured: let go of everything.
    CallbackReturn on_cleanup(const State&) override {
        release();
        return CallbackReturn::SUCCESS;
    }

    // any state -> finalized: the end.
    CallbackReturn on_shutdown(const State&) override {
        release();
        return CallbackReturn::SUCCESS;
    }

private:
    void release() {
        timer_.reset();
        scan_pub_.reset();
        imu_pub_.reset();
        sensor_.reset();
    }

    void read_and_publish() {
        const robot::Reading reading = sensor_->read();   // virtual call: lidar or imu
        if (scan_pub_) publish_scan(reading);
        if (imu_pub_) publish_imu(reading);
    }

    void publish_scan(const robot::Reading& reading) {
        LaserScan msg;
        msg.header.stamp = now();              // when it was measured
        msg.header.frame_id = "lidar_link";    // which part of the robot measured it
        msg.angle_increment = static_cast<float>(2.0 * M_PI / reading.values.size());   // 1 degree, in radians
        msg.angle_min = 0.0f;
        msg.angle_max = msg.angle_increment * static_cast<float>(reading.values.size() - 1);
        msg.range_min = 0.05f;
        msg.range_max = 10.0f;
        msg.ranges.assign(reading.values.begin(), reading.values.end());   // 360 distances
        scan_pub_->publish(msg);
    }

    void publish_imu(const robot::Reading& reading) {
        Imu msg;
        msg.header.stamp = now();
        msg.header.frame_id = "imu_link";
        msg.linear_acceleration.x = reading.values.at(0);
        msg.linear_acceleration.y = reading.values.at(1);
        msg.linear_acceleration.z = reading.values.at(2);
        msg.angular_velocity.x = reading.values.at(3);
        msg.angular_velocity.y = reading.values.at(4);
        msg.angular_velocity.z = reading.values.at(5);
        msg.orientation_covariance[0] = -1.0;   // ROS rule: -1 means "I don't measure orientation"
        imu_pub_->publish(msg);
    }

    double rate_hz_ = 10.0;
    std::unique_ptr<robot::Sensor> sensor_;
    rclcpp_lifecycle::LifecyclePublisher<LaserScan>::SharedPtr scan_pub_;
    rclcpp_lifecycle::LifecyclePublisher<Imu>::SharedPtr imu_pub_;
    rclcpp::TimerBase::SharedPtr timer_;
};
