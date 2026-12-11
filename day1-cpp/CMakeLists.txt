cmake_minimum_required(VERSION 3.20)
project(robot_day1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Download GoogleTest from GitHub during the first build
include(FetchContent)
FetchContent_Declare(googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(googletest)

# Target 1: the library (shared code, no main)
add_library(robot_core src/speed.cpp)
target_include_directories(robot_core PUBLIC include)

# Target 2: the program
add_executable(robot_app app/main.cpp)
target_link_libraries(robot_app PRIVATE robot_core)

# Target 3: the tests, now using GoogleTest (gtest_main supplies main())
add_executable(robot_tests tests/test_speed.cpp)
target_link_libraries(robot_tests PRIVATE robot_core GTest::gtest_main)

# Target 4: a program with a planted memory bug, to see what ASan does
add_executable(asan_demo demos/asan_demo.cpp)

# Register every TEST(...) with ctest
enable_testing()
include(GoogleTest)
gtest_discover_tests(robot_tests)
