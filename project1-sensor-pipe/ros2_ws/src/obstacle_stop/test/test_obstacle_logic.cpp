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

// Step 14 finding: the replay's gap, then people 1.19 m away. Without a reset, the old "GO"
// survives one scan (it needs 2 in a row to change its mind). After reset() it stops at once.
TEST(StopDecider, AfterAGapItStartsAgainFromStop) {
    StopDecider d(2.0f, 2.3f, 2);
    d.update(3.0f);
    ASSERT_FALSE(d.update(3.0f));     // path free: GO
    EXPECT_FALSE(d.update(1.19f));    // the old problem: one close scan is not enough to stop

    StopDecider fixed(2.0f, 2.3f, 2);
    fixed.update(3.0f);
    ASSERT_FALSE(fixed.update(3.0f));
    fixed.reset();                    // a gap in the data
    EXPECT_FALSE(fixed.update(1.19f)); // stops on the very first scan after the gap
    EXPECT_TRUE(fixed.update(3.0f));  // and a free path again needs 2 scans in a row
    EXPECT_FALSE(fixed.update(3.0f));
}
