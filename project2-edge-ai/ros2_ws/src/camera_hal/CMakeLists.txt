cmake_minimum_required(VERSION 3.20)
project(camera_hal LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

find_package(ament_cmake REQUIRED)
find_package(pluginlib REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rosbag2_compression REQUIRED)
find_package(rosbag2_cpp REQUIRED)
find_package(sensor_msgs REQUIRED)
# OpenCV: Ubuntu ships OpenCV's CMake file only in the full libopencv-dev (113 packages, with the Qt
# window toolkit). We installed just 4 parts (Dockerfile.ros), so we point CMake at them ourselves.
find_path(OPENCV_INCLUDE_DIR opencv2/core.hpp PATH_SUFFIXES opencv4 REQUIRED)
add_library(opencv_parts INTERFACE)
target_include_directories(opencv_parts SYSTEM INTERFACE ${OPENCV_INCLUDE_DIR})   # SYSTEM: hide warnings from OpenCV's own headers
foreach(part core imgproc imgcodecs videoio)
  find_library(OPENCV_${part} opencv_${part} REQUIRED)
  target_link_libraries(opencv_parts INTERFACE ${OPENCV_${part}})
endforeach()

# 1. The interface (only a header). Other packages can use it to write their own cameras.
add_library(camera_interface INTERFACE)
target_include_directories(camera_interface INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include/${PROJECT_NAME}>)

# 2. The cameras: ONE shared library (.so) that pluginlib loads at run time.
add_library(camera_hal_plugins SHARED
  src/sim_camera.cpp src/video_file_camera.cpp src/recorded_camera.cpp src/mock_camera.cpp)
target_link_libraries(camera_hal_plugins PRIVATE camera_interface pluginlib::pluginlib
  rosbag2_cpp::rosbag2_cpp rosbag2_compression::rosbag2_compression ${sensor_msgs_TARGETS} opencv_parts)
pluginlib_export_plugin_description_file(camera_hal plugins.xml)   # "these are cameras" (the list)

# 3. The node. Note: it does NOT link camera_hal_plugins. It only knows the interface.
add_executable(camera_node src/camera_node.cpp)
target_link_libraries(camera_node PRIVATE camera_interface pluginlib::pluginlib rclcpp::rclcpp
  ${sensor_msgs_TARGETS} opencv_parts)

install(TARGETS camera_interface EXPORT export_${PROJECT_NAME})
install(TARGETS camera_hal_plugins LIBRARY DESTINATION lib)
install(TARGETS camera_node DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY include/ DESTINATION include/${PROJECT_NAME})
ament_export_targets(export_${PROJECT_NAME})
ament_export_dependencies(pluginlib)

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  # The test finds the cameras the same way the node does: through the installed list.
  ament_add_gtest(test_cameras test/test_cameras.cpp
    APPEND_ENV AMENT_PREFIX_PATH=${CMAKE_INSTALL_PREFIX})
  target_link_libraries(test_cameras camera_interface pluginlib::pluginlib)
endif()

ament_package()
