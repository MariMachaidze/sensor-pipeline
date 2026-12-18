cmake_minimum_required(VERSION 3.20)
project(qos_lab LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(robot_msgs REQUIRED)

add_executable(sender src/sender.cpp)
target_link_libraries(sender PRIVATE rclcpp::rclcpp ${robot_msgs_TARGETS})

add_executable(receiver src/receiver.cpp)
target_link_libraries(receiver PRIVATE rclcpp::rclcpp ${robot_msgs_TARGETS})

install(TARGETS sender receiver DESTINATION lib/${PROJECT_NAME})
ament_package()
