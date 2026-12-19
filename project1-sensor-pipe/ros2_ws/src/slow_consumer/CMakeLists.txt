cmake_minimum_required(VERSION 3.20)
project(slow_consumer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(robot_msgs REQUIRED)

add_executable(producer src/producer.cpp)
target_link_libraries(producer PRIVATE rclcpp::rclcpp ${robot_msgs_TARGETS})

add_executable(consumer src/consumer.cpp)
target_link_libraries(consumer PRIVATE rclcpp::rclcpp ${robot_msgs_TARGETS})

install(TARGETS producer consumer DESTINATION lib/${PROJECT_NAME})
ament_package()
