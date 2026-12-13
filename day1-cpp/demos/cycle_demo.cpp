// Version 1: Robot and Arm own each other with shared_ptr.
#include <iostream>
#include <memory>

#include "robot/ownership.hpp"

struct Frame {};

// The robot lives inside its own function. (Leak checkers scan memory for anything that
// looks like an address; a stale copy left in main's memory would hide the leak.)
__attribute__((noinline)) void build_robot() {
    std::cout << "creating robot R2 (cycle version)\n";
    auto robot = robot::cycle::make_robot("R2");
    std::cout << "  robot owners: " << robot.use_count()
              << ", arm owners: " << robot->arm.use_count() << "\n";
    std::cout << "leaving the scope...\n";
}

// Overwrite the old stack memory, so no stale address is left behind.
__attribute__((noinline)) void scrub_stack() {
    volatile char junk[4096];
    for (auto& c : junk) c = 0;
}

int main() {
    // Prediction 1: three owners of one Frame
    auto a = std::make_shared<Frame>();
    auto b = a;
    auto c = a;
    std::cout << "Frame owners: " << a.use_count() << "\n\n";

    build_robot();
    scrub_stack();
    std::cout << "end of main\n";
    return 0;
}
