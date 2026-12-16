// Step 14: the bounded queue must never lose, repeat or invent an item, and must close cleanly.
#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <thread>
#include <vector>

#include "robot/bounded_queue.hpp"

using robot::BoundedQueue;
using namespace std::chrono_literals;

TEST(BoundedQueue, FirstInFirstOut) {
    BoundedQueue<int> q(3);
    q.push(1);
    q.push(2);
    q.push(3);
    EXPECT_EQ(q.pop(), 1);
    EXPECT_EQ(q.pop(), 2);
    EXPECT_EQ(q.pop(), 3);
}

TEST(BoundedQueue, PushSleepsWhileFull) {
    BoundedQueue<int> q(1);
    q.push(1);
    std::atomic<bool> second_push_done{false};
    std::jthread cook([&] { q.push(2); second_push_done = true; });
    std::this_thread::sleep_for(50ms);
    EXPECT_FALSE(second_push_done);   // no room yet
    EXPECT_EQ(q.pop(), 1);            // makes room
    EXPECT_EQ(q.pop(), 2);            // nothing was deleted
}

TEST(BoundedQueue, CloseLetsWaitersFinishThePlates) {
    BoundedQueue<int> q(3);
    q.push(1);
    q.push(2);
    q.close();
    EXPECT_EQ(q.pop(), 1);
    EXPECT_EQ(q.pop(), 2);
    EXPECT_EQ(q.pop(), std::nullopt);
    EXPECT_FALSE(q.push(3));
}

TEST(BoundedQueue, CloseWakesAllSleepingWaiters) {
    BoundedQueue<int> q(3);
    std::atomic<int> went_home{0};
    {
        std::vector<std::jthread> waiters;
        for (int i = 0; i < 4; ++i)
            waiters.emplace_back([&] { if (!q.pop()) ++went_home; });
        std::this_thread::sleep_for(50ms);
        q.close();
    }   // joins all 4; this would freeze if close() woke only one
    EXPECT_EQ(went_home, 4);
}

TEST(BoundedQueue, CloseWakesASleepingCook) {
    BoundedQueue<int> q(1);
    q.push(1);
    std::atomic<bool> refused{false};
    {
        std::jthread cook([&] { refused = !q.push(2); });
        std::this_thread::sleep_for(50ms);
        q.close();
    }
    EXPECT_TRUE(refused);
}

TEST(BoundedQueue, WorksWithMoveOnlyItems) {
    BoundedQueue<std::unique_ptr<int>> q(1);   // unique_ptr can't be copied: the queue must move
    q.push(std::make_unique<int>(42));
    auto item = q.pop();
    ASSERT_TRUE(item.has_value());
    EXPECT_EQ(**item, 42);
}

TEST(BoundedQueue, ZeroCapacityIsRejected) {
    EXPECT_THROW(BoundedQueue<int>(0), std::invalid_argument);
}

// 4 cooks, 4 waiters, 1,000,000 different numbers. Each one must arrive exactly once.
TEST(BoundedQueue, MillionItemsArriveExactlyOnce) {
    constexpr int kCooks = 4, kWaiters = 4, kPerCook = 250'000;
    constexpr int kTotal = kCooks * kPerCook;
    BoundedQueue<int> q(64);
    std::vector<std::vector<int>> taken(kWaiters);   // each waiter writes only to their own list

    {
        std::vector<std::jthread> waiters;
        for (int w = 0; w < kWaiters; ++w)
            waiters.emplace_back([&, w] {
                while (auto item = q.pop()) taken[w].push_back(*item);
            });
        {
            std::vector<std::jthread> cooks;
            for (int c = 0; c < kCooks; ++c)
                cooks.emplace_back([&, c] {
                    for (int i = 0; i < kPerCook; ++i) q.push(c * kPerCook + i);
                });
        }            // all cooks are finished (joined)
        q.close();   // only now: no new items
    }                // all waiters are finished (joined)

    std::vector<int> times_seen(kTotal, 0);
    for (const auto& list : taken)
        for (int item : list) ++times_seen[item];

    int lost = 0, repeated = 0;
    for (int n : times_seen) {
        if (n == 0) ++lost;
        if (n > 1) ++repeated;
    }
    EXPECT_EQ(lost, 0);
    EXPECT_EQ(repeated, 0);
}
