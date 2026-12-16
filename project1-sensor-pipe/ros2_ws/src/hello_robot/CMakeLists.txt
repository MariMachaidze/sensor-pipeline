cmake_minimum_required(VERSION 3.20)
project(hello_robot LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

find_package(ament_cmake REQUIRED)   # ROS 2's helper for CMake
find_package(rclcpp REQUIRED)        # the ROS 2 C++ library
find_package(std_msgs REQUIRED)      # ready-made message types
find_package(std_srvs REQUIRED)      # ready-made service types

add_executable(talker src/talker.cpp)
target_link_libraries(talker PRIVATE rclcpp::rclcpp ${std_msgs_TARGETS} ${std_srvs_TARGETS})

add_executable(listener src/listener.cpp)
target_link_libraries(listener PRIVATE rclcpp::rclcpp ${std_msgs_TARGETS})

# Put the files where "ros2 run" and "ros2 launch" look for them
install(TARGETS talker listener DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY launch DESTINATION share/${PROJECT_NAME})

ament_package()
