cmake_minimum_required(VERSION 3.20)
project(robot_frames LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(tf2 REQUIRED)
find_package(tf2_ros REQUIRED)
find_package(tf2_geometry_msgs REQUIRED)

add_executable(where_is_it src/where_is_it.cpp)
target_link_libraries(where_is_it PRIVATE rclcpp::rclcpp tf2_ros::tf2_ros
  tf2_geometry_msgs::tf2_geometry_msgs ${geometry_msgs_TARGETS})

install(TARGETS where_is_it DESTINATION lib/${PROJECT_NAME})
install(PROGRAMS scripts/draw_frames.py DESTINATION lib/${PROJECT_NAME} RENAME draw_frames)
install(DIRECTORY urdf launch DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_camera_to_base test/test_camera_to_base.cpp)
  target_link_libraries(test_camera_to_base tf2::tf2 tf2_geometry_msgs::tf2_geometry_msgs ${geometry_msgs_TARGETS})
endif()

ament_package()
