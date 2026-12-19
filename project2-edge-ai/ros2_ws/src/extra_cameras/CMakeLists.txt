cmake_minimum_required(VERSION 3.20)
project(extra_cameras LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
add_compile_options(-Wall -Wextra)

find_package(ament_cmake REQUIRED)
find_package(camera_hal REQUIRED)   # for the Camera interface (camera_hal::camera_interface)
find_package(pluginlib REQUIRED)

add_library(extra_cameras SHARED src/colour_bars_camera.cpp)
target_link_libraries(extra_cameras PRIVATE camera_hal::camera_interface pluginlib::pluginlib)
# First word = the package of the BASE class: "add these to camera_hal's list of cameras".
pluginlib_export_plugin_description_file(camera_hal plugins.xml)

install(TARGETS extra_cameras LIBRARY DESTINATION lib)
ament_package()
