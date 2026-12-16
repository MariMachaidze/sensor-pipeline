// Step 13: the planner must get the scan whether it arrives before or after the lidar,
// and it must wake up when asked to stop.
#include <gtest/gtest.h>

#include <chrono>
#include <thread>

#include "robot/scan_box.hpp"

TEST(ScanBox, ScanPutBeforeTheWaitIsNotLost) {
    robot::ScanBox box;
    box.put(42);
    EXPECT_EQ(box.take(), 42);
}

TEST(ScanBox, PlannerSleepsUntilTheScanArrives) {
    robot::ScanBox box;
    std::thread lidar([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        box.put(7);
    });
    EXPECT_EQ(box.take(), 7);
    lidar.join();
}

TEST(ScanBox, SleepingPlannerWakesUpWhenAskedToStop) {
    robot::ScanBox box;
    bool went_home = false;
    {
        std::jthread planner([&](std::stop_token stop) {
            went_home = !box.take(stop).has_value();
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }   // ~jthread: ask to stop, then join. This would freeze if take() ignored the stop.
    EXPECT_TRUE(went_home);
}
