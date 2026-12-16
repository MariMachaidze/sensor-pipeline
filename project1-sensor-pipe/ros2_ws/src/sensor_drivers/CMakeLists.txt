cmake_minimum_required(VERSION 3.20)
project(sensor_drivers LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_lifecycle REQUIRED)
find_package(sensor_msgs REQUIRED)

# Your Day 1 code, used as it is. The container sees that folder as /day1-cpp.
set(DAY1_DIR /day1-cpp CACHE PATH "Where the Day 1 code is")
add_library(day1_sensor STATIC ${DAY1_DIR}/src/sensor.cpp)
target_include_directories(day1_sensor PUBLIC ${DAY1_DIR}/include)

add_executable(sensor_driver src/main.cpp)
target_include_directories(sensor_driver PRIVATE include)
target_link_libraries(sensor_driver PRIVATE day1_sensor
  rclcpp::rclcpp rclcpp_lifecycle::rclcpp_lifecycle ${sensor_msgs_TARGETS})

install(TARGETS sensor_driver DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY launch DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_sensor_driver test/test_sensor_driver.cpp)
  target_include_directories(test_sensor_driver PRIVATE include)
  target_link_libraries(test_sensor_driver day1_sensor
    rclcpp::rclcpp rclcpp_lifecycle::rclcpp_lifecycle ${sensor_msgs_TARGETS})
endif()

ament_package()
