// The camera sees something. Where is it from the ROBOT's point of view?
// Usage: ros2 run robot_frames where_is_it --ros-args -p x:=0.0 -p y:=0.0 -p z:=2.0
#include <cstdio>
#include <memory>
#include <string>

#include "geometry_msgs/msg/point_stamped.hpp"
#include "rclcpp/rclcpp.hpp"
#include "tf2_geometry_msgs/tf2_geometry_msgs.hpp"   // teaches tf2 how to move a PointStamped
#include "tf2_ros/buffer.h"
#include "tf2_ros/transform_listener.h"

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    auto node = std::make_shared<rclcpp::Node>("where_is_it");

    // The point, in the camera's own frame (camera rule: z = forward, x = right, y = down).
    geometry_msgs::msg::PointStamped seen;
    seen.header.frame_id = node->declare_parameter("frame", std::string("D455_1"));
    seen.point.x = node->declare_parameter("x", 0.0);
    seen.point.y = node->declare_parameter("y", 0.0);
    seen.point.z = node->declare_parameter("z", 2.0);
    const std::string target = node->declare_parameter("target", std::string("base_link"));

    // The buffer remembers where every frame is; the listener fills it from /tf and /tf_static.
    tf2_ros::Buffer buffer(node->get_clock());
    tf2_ros::TransformListener listener(buffer, node);

    geometry_msgs::msg::PointStamped result;
    try {
        result = buffer.transform(seen, target, tf2::durationFromSec(5.0));   // wait at most 5 s
    } catch (const tf2::TransformException& e) {
        std::fprintf(stderr, "can't convert: %s\nIs robot.launch.py running?\n", e.what());
        rclcpp::shutdown();
        return 1;
    }

    std::printf("%-14s sees it at:  x %6.3f   y %6.3f   z %6.3f  (metres)\n", seen.header.frame_id.c_str(),
                seen.point.x, seen.point.y, seen.point.z);
    std::printf("%-14s sees it at:  x %6.3f   y %6.3f   z %6.3f  (metres)\n", target.c_str(),
                result.point.x, result.point.y, result.point.z);
    rclcpp::shutdown();
}
