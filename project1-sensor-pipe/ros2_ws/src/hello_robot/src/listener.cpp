// Receives the distance and warns when the wall is closer than 1 metre.
#include <memory>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/float64.hpp"

using std_msgs::msg::Float64;

class Listener : public rclcpp::Node {
public:
    Listener() : Node("listener") {
        // Same topic name and same type as the talker, or they won't connect.
        subscription_ = create_subscription<Float64>(
            "distance", 10, [this](const Float64& msg) { on_distance(msg); });
    }

private:
    void on_distance(const Float64& msg) {   // the callback: runs once per message
        if (msg.data < 1.0)
            RCLCPP_WARN(get_logger(), "got %.2f m: TOO CLOSE", msg.data);
        else
            RCLCPP_INFO(get_logger(), "got %.2f m", msg.data);
    }

    rclcpp::Subscription<Float64>::SharedPtr subscription_;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<Listener>());
    rclcpp::shutdown();
}
