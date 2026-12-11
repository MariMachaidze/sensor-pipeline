#include <gtest/gtest.h>

#include "robot/speed.hpp"

TEST(ClampSpeed, InsideLimitUnchanged) {
    EXPECT_EQ(robot::clamp_speed(0.5, 1.5), 0.5);
}

TEST(ClampSpeed, CapsForward) {
    EXPECT_EQ(robot::clamp_speed(5.0, 1.5), 1.5);
}

TEST(ClampSpeed, CapsBackward) {
    EXPECT_EQ(robot::clamp_speed(-5.0, 1.5), -1.5);
}
