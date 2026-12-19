cmake_minimum_required(VERSION 3.20)
project(obstacle_stop LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)   # 120,000 points per scan: we want the fast version
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(robot_msgs REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(visualization_msgs REQUIRED)

add_executable(detector src/detector.cpp)
target_include_directories(detector PRIVATE include)
target_link_libraries(detector PRIVATE rclcpp::rclcpp ${sensor_msgs_TARGETS} ${robot_msgs_TARGETS}
  ${std_msgs_TARGETS} ${visualization_msgs_TARGETS})

add_executable(motor src/motor.cpp)
target_link_libraries(motor PRIVATE rclcpp::rclcpp ${robot_msgs_TARGETS} ${std_msgs_TARGETS})

install(TARGETS detector motor DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY launch DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_obstacle_logic test/test_obstacle_logic.cpp)
  target_include_directories(test_obstacle_logic PRIVATE include)
endif()

ament_package()
