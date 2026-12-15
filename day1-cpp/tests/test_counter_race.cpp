// Step 11: the safe counters must give the exact answer, every time.
// (No test for count_broken: its answer is random, and TSan would flag it.)
#include <gtest/gtest.h>

#include "robot/counter_race.hpp"

TEST(CounterRace, MutexIsExact) {
    for (int run = 0; run < 10; ++run)
        EXPECT_EQ(robot::count_mutex(4, 100'000), 400'000);
}

TEST(CounterRace, AtomicIsExact) {
    for (int run = 0; run < 10; ++run)
        EXPECT_EQ(robot::count_atomic(4, 100'000), 400'000);
}

TEST(CounterRace, OneThreadNeedsNoProtection) {
    // A single thread can't race with itself.
    EXPECT_EQ(robot::count_broken(1, 100'000), 100'000);
}
