cmake_minimum_required(VERSION 3.20)
project(robot_msgs)

find_package(ament_cmake REQUIRED)
find_package(std_msgs REQUIRED)
find_package(rosidl_default_generators REQUIRED)

# Turns the .msg file into C++ and Python code
rosidl_generate_interfaces(${PROJECT_NAME} "msg/ObstacleAlert.msg" DEPENDENCIES std_msgs)

ament_export_dependencies(rosidl_default_runtime)
ament_package()
