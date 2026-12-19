cmake_minimum_required(VERSION 3.20)
project(sensor_sync LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(message_filters REQUIRED)

add_executable(sync_check src/sync_check.cpp)
target_link_libraries(sync_check PRIVATE rclcpp::rclcpp message_filters::message_filters ${sensor_msgs_TARGETS})
install(TARGETS sync_check DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_sync test/test_sync.cpp)
  target_link_libraries(test_sync rclcpp::rclcpp message_filters::message_filters ${sensor_msgs_TARGETS})
endif()

ament_package()
