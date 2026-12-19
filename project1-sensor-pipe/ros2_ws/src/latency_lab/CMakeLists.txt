cmake_minimum_required(VERSION 3.20)
project(latency_lab LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)
# Timing a debug build measures the wrong thing: build optimized unless told otherwise.
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_components REQUIRED)
find_package(robot_msgs REQUIRED)

# Both nodes go into one shared library, so a container program can load them.
add_library(latency_nodes SHARED src/source.cpp src/sink.cpp)
target_include_directories(latency_nodes PRIVATE include)
target_link_libraries(latency_nodes PRIVATE rclcpp::rclcpp rclcpp_components::component ${robot_msgs_TARGETS})
# Registers each component by name, and ALSO makes a small stand-alone program for it.
rclcpp_components_register_node(latency_nodes PLUGIN "latency_lab::Source" EXECUTABLE source)
rclcpp_components_register_node(latency_nodes PLUGIN "latency_lab::Sink" EXECUTABLE sink)

install(TARGETS latency_nodes LIBRARY DESTINATION lib ARCHIVE DESTINATION lib RUNTIME DESTINATION bin)
install(DIRECTORY launch DESTINATION share/${PROJECT_NAME})
install(PROGRAMS scripts/draw_latency.py DESTINATION lib/${PROJECT_NAME} RENAME draw_latency)

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_latency test/test_latency.cpp)
  target_include_directories(test_latency PRIVATE include)
  target_link_libraries(test_latency rclcpp::rclcpp ${robot_msgs_TARGETS})
endif()

ament_package()
