// Pretends to be a distance sensor: the robot drives towards a wall.
// Publishes the distance twice a second. The /reset service moves the robot back to the start.
#include <algorithm>
#include <chrono>
#include <memory>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/float64.hpp"
#include "std_srvs/srv/trigger.hpp"

using namespace std::chrono_literals;   // lets us write 500ms
using std_msgs::msg::Float64;
using std_srvs::srv::Trigger;

class Talker : public rclcpp::Node {
public:
    Talker() : Node("talker") {
        // Topic: send to anyone who listens. 10 = keep at most 10 messages waiting.
        publisher_ = create_publisher<Float64>("distance", 10);

        // Timer: call publish_distance() every 500 ms.
        timer_ = create_wall_timer(500ms, [this] { publish_distance(); });

        // Service: someone asks, we do it and answer.
        service_ = create_service<Trigger>(
            "reset", [this](const std::shared_ptr<Trigger::Request>,
                            std::shared_ptr<Trigger::Response> response) {
                distance_ = kStart;
                response->success = true;
                response->message = "robot is back at the start";
            });
    }

private:
    static constexpr double kStart = 5.0;   // metres

    void publish_distance() {
        Float64 msg;
        msg.data = distance_;
        publisher_->publish(msg);
        RCLCPP_INFO(get_logger(), "sent %.2f m", distance_);
        distance_ = std::max(0.0, distance_ - 0.25);   // drive closer, stop at the wall
    }

    double distance_ = kStart;
    rclcpp::Publisher<Float64>::SharedPtr publisher_;
    rclcpp::TimerBase::SharedPtr timer_;
    rclcpp::Service<Trigger>::SharedPtr service_;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);                   // start ROS 2
    rclcpp::spin(std::make_shared<Talker>());   // wait, and run the timer/service when needed
    rclcpp::shutdown();                         // after Ctrl+C
}
