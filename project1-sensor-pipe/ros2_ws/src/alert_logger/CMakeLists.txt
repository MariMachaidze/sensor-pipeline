cmake_minimum_required(VERSION 3.20)
project(alert_logger LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(robot_msgs REQUIRED)
find_package(Threads REQUIRED)

# Your Day 1 BoundedQueue is a header, so we only need to know where it is.
set(DAY1_DIR /day1-cpp CACHE PATH "Where the Day 1 code is")

add_executable(logger src/logger.cpp)
target_include_directories(logger PRIVATE include ${DAY1_DIR}/include)
target_link_libraries(logger PRIVATE rclcpp::rclcpp ${robot_msgs_TARGETS} Threads::Threads)

install(TARGETS logger DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_row_writer test/test_row_writer.cpp)
  target_include_directories(test_row_writer PRIVATE include ${DAY1_DIR}/include)
  target_link_libraries(test_row_writer Threads::Threads)
endif()

ament_package()
