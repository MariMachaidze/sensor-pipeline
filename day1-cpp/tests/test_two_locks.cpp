// Step 12: both fixes must finish and count every update.
// (No test for Opposite: it would freeze the test run.)
#include <gtest/gtest.h>

#include <thread>

#include "robot/two_locks.hpp"

namespace {
long run_both(robot::LockStyle style, long rounds) {
    robot::RobotState s;
    std::thread a([&] { robot::planner(s, rounds, style); });
    std::thread b([&] { robot::localizer(s, rounds, style); });
    a.join();
    b.join();
    return s.updates;
}
}  // namespace

TEST(TwoLocks, SameOrderNeverDeadlocks) {
    for (int run = 0; run < 20; ++run)
        EXPECT_EQ(run_both(robot::LockStyle::Ordered, 10'000), 20'000);
}

TEST(TwoLocks, ScopedLockNeverDeadlocks) {
    for (int run = 0; run < 20; ++run)
        EXPECT_EQ(run_both(robot::LockStyle::Scoped, 10'000), 20'000);
}
