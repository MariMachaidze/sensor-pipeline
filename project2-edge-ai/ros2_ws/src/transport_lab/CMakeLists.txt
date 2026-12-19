cmake_minimum_required(VERSION 3.20)
project(transport_lab LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
add_compile_options(-Wall -Wextra)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)

add_executable(picture_counter src/picture_counter.cpp)
target_link_libraries(picture_counter PRIVATE rclcpp::rclcpp ${sensor_msgs_TARGETS})
install(TARGETS picture_counter DESTINATION lib/${PROJECT_NAME})

ament_package()
