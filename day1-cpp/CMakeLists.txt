cmake_minimum_required(VERSION 3.20)
project(robot_day1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Target 1: the library (shared code, no main)
add_library(robot_core src/speed.cpp)
target_include_directories(robot_core PUBLIC include)

# Target 2: the program
add_executable(robot_app app/main.cpp)
target_link_libraries(robot_app PRIVATE robot_core)

# Target 3: the tests
add_executable(robot_tests tests/test_speed.cpp)
target_link_libraries(robot_tests PRIVATE robot_core)

enable_testing()
add_test(NAME speed_tests COMMAND robot_tests)
