#pragma once

namespace robot {

// Keep a requested wheel speed inside [-max_speed, +max_speed].
double clamp_speed(double requested, double max_speed);

}  // namespace robot
