#include <iostream>

#include "robot/speed.hpp"

int main() {
    double asked = 5.0;  // someone asks for 5 m/s
    double max = 1.5;    // the robot can only do 1.5 m/s
    std::cout << "asked " << asked << " m/s, driving at "
              << robot::clamp_speed(asked, max) << " m/s\n";
    return 0;
}
