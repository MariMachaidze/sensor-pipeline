// Version 2: the Arm's back-pointer is a weak_ptr.
#include <iostream>
#include <memory>

#include "robot/ownership.hpp"

int main() {
    std::cout << "creating robot R2 (fixed version)\n";
    {
        auto robot = robot::fixed::make_robot("R2");
        std::cout << "  robot owners: " << robot.use_count()
                  << ", arm owners: " << robot->arm.use_count() << "\n";
        std::cout << "  arm says its robot is: " << robot->arm->owner_name() << "\n";
        std::cout << "leaving the scope...\n";
    }

    // Prediction 4: keep the arm, let the robot go, then ask the arm about its robot
    std::cout << "\ncreating robot R3, keeping only its arm\n";
    std::shared_ptr<robot::fixed::Arm> arm;
    {
        auto robot = robot::fixed::make_robot("R3");
        arm = robot->arm;  // a second owner of the arm
    }  // the robot's last owner is gone here
    std::cout << "  arm says its robot is: " << arm->owner_name() << "\n";

    std::cout << "end of main\n";
    return 0;
}
