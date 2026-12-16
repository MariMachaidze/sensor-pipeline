#include <gtest/gtest.h>

#include <cmath>
#include <vector>

#include "obstacle_stop/obstacle_logic.hpp"

TEST(InPath, KeepsOnlyWhatTheRobotCouldHit) {
    const Path path;
    EXPECT_TRUE(in_path(path, 1.0f, 0.0f, 0.0f));     // straight ahead
    EXPECT_FALSE(in_path(path, 1.0f, 0.0f, -0.54f));  // floor
    EXPECT_FALSE(in_path(path, 1.0f, 0.0f, 2.0f));    // ceiling
    EXPECT_FALSE(in_path(path, 1.0f, 0.9f, 0.0f));    // wall on the left
    EXPECT_FALSE(in_path(path, 1.0f, -0.9f, 0.0f));   // wall on the right
    EXPECT_FALSE(in_path(path, -1.0f, 0.0f, 0.0f));   // behind
}

TEST(NearestObstacle, IgnoresOneStrayPoint) {
    std::vector<float> distances(50, 3.0f);   // a real object at 3 m
    distances.push_back(0.5f);                // one noisy point
    EXPECT_FLOAT_EQ(nearest_obstacle(distances, 10), 3.0f);
}

TEST(NearestObstacle, TooFewPointsMeansEmpty) {
    EXPECT_TRUE(std::isinf(nearest_obstacle({}, 10)));
    EXPECT_TRUE(std::isinf(nearest_obstacle(std::vector<float>(9, 0.5f), 10)));
    EXPECT_FLOAT_EQ(nearest_obstacle(std::vector<float>(10, 0.5f), 10), 0.5f);
}

TEST(StopDecider, StartsStoppedAndNeedsTwoScansToChange) {
    StopDecider d(2.0f, 2.3f, 2);
    EXPECT_TRUE(d.update(5.0f));    // free once: not enough
    EXPECT_FALSE(d.update(5.0f));   // free twice: go
    EXPECT_FALSE(d.update(1.0f));   // close once: not enough
    EXPECT_FALSE(d.update(5.0f));   // free again: the count starts over
    EXPECT_FALSE(d.update(1.0f));
    EXPECT_TRUE(d.update(1.0f));    // close twice: stop
}

TEST(StopDecider, DoesNotFlickerAroundTheStopDistance) {
    StopDecider d(2.0f, 2.3f, 2);
    for (float distance : {1.9f, 2.1f, 2.1f, 1.9f, 1.9f, 2.2f, 2.2f}) EXPECT_TRUE(d.update(distance));
    d.update(2.4f);
    EXPECT_FALSE(d.update(2.4f));
}
