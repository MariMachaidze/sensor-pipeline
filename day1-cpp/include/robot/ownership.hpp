#pragma once

#include <iostream>
#include <memory>
#include <string>

// Two versions of the same Robot <-> Arm link.

// ---- Version 1: the cycle (BUG) ----
namespace robot::cycle {

struct Robot;

struct Arm {
    std::shared_ptr<Robot> robot;  // BUG: the back-pointer OWNS the robot
    ~Arm() { std::cout << "  Arm destroyed\n"; }
};

struct Robot {
    std::string name;
    std::shared_ptr<Arm> arm;  // the robot owns its arm
    ~Robot() { std::cout << "  Robot " << name << " destroyed\n"; }
};

inline std::shared_ptr<Robot> make_robot(const std::string& name) {
    auto r = std::make_shared<Robot>();
    r->name = name;
    r->arm = std::make_shared<Arm>();
    r->arm->robot = r;  // closes the loop: robot -> arm -> robot
    return r;
}

}  // namespace robot::cycle

// ---- Version 2: fixed with weak_ptr ----
namespace robot::fixed {

struct Robot;

struct Arm {
    std::weak_ptr<Robot> robot;  // FIX: knows its robot, but does NOT keep it alive
    std::string owner_name() const;
    ~Arm() { std::cout << "  Arm destroyed\n"; }
};

struct Robot {
    std::string name;
    std::shared_ptr<Arm> arm;  // the robot still owns its arm
    ~Robot() { std::cout << "  Robot " << name << " destroyed\n"; }
};

inline std::string Arm::owner_name() const {
    if (std::shared_ptr<Robot> r = robot.lock())  // "is my robot still alive?"
        return r->name;                           // yes: safe to use while r exists
    return "(robot is gone)";                     // no: lock() gave back an empty pointer
}

inline std::shared_ptr<Robot> make_robot(const std::string& name) {
    auto r = std::make_shared<Robot>();
    r->name = name;
    r->arm = std::make_shared<Arm>();
    r->arm->robot = r;  // a weak link: the robot's count does not go up
    return r;
}

}  // namespace robot::fixed
