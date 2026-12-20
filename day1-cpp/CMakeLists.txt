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

# Download nlohmann/json (the JSON library) the same way
FetchContent_Declare(json
  URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(json)

# Turn on the compiler's warnings for OUR code (added after the downloads, so it doesn't apply to them).
# -Wall and -Wextra catch many real bugs, e.g. a missing virtual destructor (step 10).
add_compile_options(-Wall -Wextra)

# Target 1: the library (shared code, no main)
add_library(robot_core src/speed.cpp src/serial_port.cpp src/sensor_log.cpp src/sensor.cpp)
target_include_directories(robot_core PUBLIC include)

# Target 2: the program
add_executable(robot_app app/main.cpp)
target_link_libraries(robot_app PRIVATE robot_core)

# Step 3: mission tracker library + its command-line program
add_library(mission_core src/mission.cpp)
target_include_directories(mission_core PUBLIC include)
target_link_libraries(mission_core PRIVATE nlohmann_json::nlohmann_json)

add_executable(mission app/mission_cli.cpp)
target_link_libraries(mission PRIVATE mission_core)

# Target 3: the tests, now using GoogleTest (gtest_main supplies main())
add_executable(robot_tests tests/test_speed.cpp tests/test_mission.cpp tests/test_serial_port.cpp
  tests/test_unique_ptr.cpp tests/test_ownership.cpp tests/test_sensor_log.cpp
  tests/test_image_frame.cpp tests/test_sensor.cpp tests/test_counter_race.cpp
  tests/test_two_locks.cpp tests/test_scan_box.cpp tests/test_bounded_queue.cpp
  tests/test_drop_oldest_queue.cpp)
target_link_libraries(robot_tests PRIVATE robot_core mission_core GTest::gtest_main)

# Target 4: a program with a planted memory bug, to see what ASan does
add_executable(asan_demo demos/asan_demo.cpp)

# Step 4: opens files and never closes them, to see what a leak does
add_executable(leak_demo demos/leak_demo.cpp)

# Step 5: two UniquePtrs owning the same object, to see a double delete
add_executable(two_owners_demo demos/two_owners_demo.cpp)
target_include_directories(two_owners_demo PRIVATE include)

# Step 6: shared_ptr cycle (leaks) and the weak_ptr fix (doesn't)
add_executable(cycle_demo demos/cycle_demo.cpp)
target_include_directories(cycle_demo PRIVATE include)
add_executable(fixed_demo demos/fixed_demo.cpp)
target_include_directories(fixed_demo PRIVATE include)

# Step 7: sensor reading logger + a demo for the predictions
add_executable(sensor_stats app/sensor_stats.cpp)
target_link_libraries(sensor_stats PRIVATE robot_core)
add_executable(step7_predictions demos/step7_predictions.cpp)

# Step 8: count copies and moves of a 4 MB frame
add_executable(copy_counter demos/copy_counter.cpp)
target_include_directories(copy_counter PRIVATE include)

# Step 9: copy vs move benchmark (run the Release build for real numbers)
add_executable(pipeline_benchmark app/pipeline_benchmark.cpp)
target_include_directories(pipeline_benchmark PRIVATE include)

# Step 10: sizes, virtual calls and slicing; and a missing virtual destructor
add_executable(step10_demo demos/step10_demo.cpp)
add_executable(no_virtual_dtor_demo demos/no_virtual_dtor_demo.cpp)

# Step 11: data race lab (broken vs mutex vs atomic counter); run it under the tsan preset too
add_executable(race_lab app/race_lab.cpp)
target_include_directories(race_lab PRIVATE include)

# Step 12: deadlock (opposite lock order) and the two fixes
add_executable(deadlock_demo app/deadlock_demo.cpp)
target_include_directories(deadlock_demo PRIVATE include)

# Step 13: waiting for data (busy waiting vs condition_variable)
add_executable(wait_demo app/wait_demo.cpp)
target_include_directories(wait_demo PRIVATE include)
# Step 13, part 2: stopping a sleeping thread (jthread + stop_token)
add_executable(stop_demo app/stop_demo.cpp)
target_include_directories(stop_demo PRIVATE include)

# Step 14: bounded queue (full, close, notify_one vs notify_all)
add_executable(queue_demo app/queue_demo.cpp)
target_include_directories(queue_demo PRIVATE include)

# Step 15: drop-oldest queue (fast camera, slow detector: picture age and drops)
add_executable(drop_demo app/drop_demo.cpp)
target_include_directories(drop_demo PRIVATE include)

# Register every TEST(...) with ctest
enable_testing()
include(GoogleTest)
gtest_discover_tests(robot_tests)
