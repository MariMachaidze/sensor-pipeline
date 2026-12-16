#include <memory>

#include "sensor_drivers/sensor_driver.hpp"

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    auto node = std::make_shared<SensorDriver>();
    rclcpp::spin(node->get_node_base_interface());   // a lifecycle node is passed to spin this way
    rclcpp::shutdown();
}
