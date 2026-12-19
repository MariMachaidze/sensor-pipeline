// A fake motor. Drives only while fresh alerts say the path is free.
#include <chrono>
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "robot_msgs/msg/obstacle_alert.hpp"
#include "std_msgs/msg/string.hpp"

using namespace std::chrono_literals;
using robot_msgs::msg::ObstacleAlert;
using Clock = std::chrono::steady_clock;   // a clock that never jumps

class Motor : public rclcpp::Node {
public:
    Motor() : Node("motor") {
        alert_sub_ = create_subscription<ObstacleAlert>(
            "obstacle_alert", 10, [this](const ObstacleAlert& alert) {
                last_alert_time_ = Clock::now();
                must_stop_ = alert.stop;
                update();   // react at once, don't wait for the timer
            });
        timer_ = create_wall_timer(50ms, [this] { update(); });   // the watchdog checks 20x a second
        // Step 14: also publish the state. Sent only when it changes, so "transient local":
        // the last one is kept and handed to anyone who subscribes later (like Foxglove).
        state_pub_ = create_publisher<std_msgs::msg::String>("motor/state", rclcpp::QoS(1).transient_local());
    }

private:
    void update() {
        const bool too_old = Clock::now() - last_alert_time_ > 500ms;
        if (too_old)
            set_state("STOPPED: no data from the detector");
        else if (must_stop_)
            set_state("STOPPED: obstacle");
        else
            set_state("DRIVING at 0.5 m/s");
    }

    void set_state(const std::string& state) {   // print only when something changes
        if (state == state_) return;
        state_ = state;
        RCLCPP_INFO(get_logger(), "%s", state.c_str());
        std_msgs::msg::String msg;
        msg.data = state;
        state_pub_->publish(msg);
    }

    Clock::time_point last_alert_time_{};   // long ago, so we start stopped
    bool must_stop_ = true;
    std::string state_;
    rclcpp::Subscription<ObstacleAlert>::SharedPtr alert_sub_;
    rclcpp::TimerBase::SharedPtr timer_;
    rclcpp::Publisher<std_msgs::msg::String>::SharedPtr state_pub_;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<Motor>());
    rclcpp::shutdown();
}
