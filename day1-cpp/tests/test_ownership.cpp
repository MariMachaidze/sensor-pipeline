#include <gtest/gtest.h>

#include <memory>

#include "robot/ownership.hpp"

TEST(SharedPtr, UseCountCountsOwners) {
    auto a = std::make_shared<int>(5);
    auto b = a;
    auto c = a;
    EXPECT_EQ(a.use_count(), 3);
    c.reset();
    EXPECT_EQ(a.use_count(), 2);
}

TEST(Ownership, CycleKeepsBothAliveForever) {
    // A weak_ptr is a perfect "watcher": it can tell if the robot still exists
    // without keeping it alive itself.
    std::weak_ptr<robot::cycle::Robot> watcher;
    {
        auto r = robot::cycle::make_robot("R2");
        watcher = r;
    }
    EXPECT_FALSE(watcher.expired());  // nobody in the test owns it, yet it's still alive: a leak

    // Clean up so the test itself doesn't leak: break the loop by hand.
    watcher.lock()->arm->robot.reset();
    EXPECT_TRUE(watcher.expired());
}

TEST(Ownership, FixedVersionIsDestroyedAtScopeEnd) {
    std::weak_ptr<robot::fixed::Robot> watcher;
    {
        auto r = robot::fixed::make_robot("R2");
        EXPECT_EQ(r.use_count(), 1);  // the arm's weak_ptr doesn't count
        watcher = r;
    }
    EXPECT_TRUE(watcher.expired());  // destroyed as soon as main let go
}

TEST(Ownership, LockGivesEmptyPointerWhenRobotIsGone) {
    std::shared_ptr<robot::fixed::Arm> arm;
    {
        auto r = robot::fixed::make_robot("R3");
        arm = r->arm;
        EXPECT_NE(arm->robot.lock(), nullptr);  // robot alive: lock() works
    }
    EXPECT_EQ(arm->robot.lock(), nullptr);  // robot gone: lock() gives empty
    EXPECT_EQ(arm->owner_name(), "(robot is gone)");
}
