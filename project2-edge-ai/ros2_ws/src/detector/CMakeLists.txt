cmake_minimum_required(VERSION 3.20)
project(detector LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)
# We time this code, and timing a build without optimizations means nothing (Day 1 step 9).
# colcon passes no build type, so choose Release here.
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(vision_msgs REQUIRED)

# ONNX Runtime: Microsoft's ready-made library, unpacked into /opt/onnxruntime by Dockerfile.ros.
# Its own CMake file points at lib64/ and include/onnxruntime/, which this download doesn't have,
# so we point CMake at the files ourselves (like OpenCV in camera_hal).
find_path(ORT_INCLUDE_DIR onnxruntime_cxx_api.h PATHS /opt/onnxruntime/include REQUIRED)
find_library(ORT_LIBRARY onnxruntime PATHS /opt/onnxruntime/lib REQUIRED)
add_library(ort INTERFACE)
target_include_directories(ort SYSTEM INTERFACE ${ORT_INCLUDE_DIR})
target_link_libraries(ort INTERFACE ${ORT_LIBRARY})

# OpenCV: only the parts installed in Dockerfile.ros (see camera_hal/CMakeLists.txt).
find_path(OPENCV_INCLUDE_DIR opencv2/core.hpp PATH_SUFFIXES opencv4 REQUIRED)
add_library(opencv_parts INTERFACE)
target_include_directories(opencv_parts SYSTEM INTERFACE ${OPENCV_INCLUDE_DIR})
foreach(part core imgproc imgcodecs)
  find_library(OPENCV_${part} opencv_${part} REQUIRED)
  target_link_libraries(opencv_parts INTERFACE ${OPENCV_${part}})
endforeach()

# Day 1's drop-oldest queue (step 5). It is one header, kept in day1-cpp/include.
# In the container that folder is mounted at /day1/include; outside, it is found next to this repo folder.
find_path(DAY1_INCLUDE_DIR robot/drop_oldest_queue.hpp
  PATHS /day1/include ${CMAKE_CURRENT_SOURCE_DIR}/../../../../day1-cpp/include REQUIRED NO_DEFAULT_PATH)

# 1. The detector itself, with no ROS in it: the node, the picture tool and the tests all use it.
add_library(yolo STATIC src/yolo.cpp)
target_include_directories(yolo PUBLIC include)
target_link_libraries(yolo PUBLIC ort opencv_parts)

# 2. The ROS node: pictures in, boxes out, every stage timed.
add_executable(detector_node src/detector_node.cpp)
target_link_libraries(detector_node PRIVATE yolo rclcpp::rclcpp ${sensor_msgs_TARGETS} ${vision_msgs_TARGETS})
target_include_directories(detector_node PRIVATE ${DAY1_INCLUDE_DIR})

# 3. The C++ twin of tools/detect_onnx.py: one picture file, same printout as Python.
add_executable(detect_picture src/detect_picture.cpp)
target_link_libraries(detect_picture PRIVATE yolo)

install(TARGETS detector_node detect_picture DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_yolo test/test_yolo.cpp)
  target_link_libraries(test_yolo yolo)
endif()

ament_package()
