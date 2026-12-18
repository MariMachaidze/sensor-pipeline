cmake_minimum_required(VERSION 3.20)
project(dds_lab LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(rmw REQUIRED)

add_executable(find_timer src/find_timer.cpp)
target_link_libraries(find_timer PRIVATE rclcpp::rclcpp ${std_msgs_TARGETS} rmw::rmw)

install(TARGETS find_timer DESTINATION lib/${PROJECT_NAME})
ament_package()
