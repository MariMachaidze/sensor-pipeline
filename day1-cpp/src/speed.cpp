#include "robot/speed.hpp"

namespace robot {

double clamp_speed(double requested, double max_speed) {
    if (requested > max_speed) return max_speed;
    if (requested < -max_speed) return -max_speed;
    return requested;
}

}  // namespace robot
