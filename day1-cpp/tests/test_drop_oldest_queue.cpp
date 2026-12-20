// Step 15: the drop-oldest queue keeps the newest items, never makes the producer wait,
// and every item is either delivered or counted as thrown out (nothing vanishes silently).
#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <thread>
#include <vector>

#include "robot/drop_oldest_queue.hpp"

using robot::DropOldestQueue;
using namespace std::chrono_literals;

TEST(DropOldestQueue, FirstInFirstOutWhileThereIsRoom) {
    DropOldestQueue<int> q(3);
    q.push(1);
    q.push(2);
    q.push(3);
    EXPECT_EQ(q.pop(), 1);
    EXPECT_EQ(q.pop(), 2);
    EXPECT_EQ(q.pop(), 3);
    EXPECT_EQ(q.dropped(), 0u);
}

TEST(DropOldestQueue, FullQueueThrowsOutTheOldest) {
    DropOldestQueue<int> q(3);
    for (int i = 1; i <= 5; ++i) q.push(i);   // 4 pushes out 1, 5 pushes out 2
    EXPECT_EQ(q.dropped(), 2u);
    EXPECT_EQ(q.pop(), 3);
    EXPECT_EQ(q.pop(), 4);
    EXPECT_EQ(q.pop(), 5);
}

// Nobody pops, and push still never waits. The step 14 queue would freeze on the 2nd push.
TEST(DropOldestQueue, CapacityOneKeepsOnlyTheNewest) {
    DropOldestQueue<int> q(1);
    for (int i = 1; i <= 1000; ++i) q.push(i);
    EXPECT_EQ(q.size(), 1u);
    EXPECT_EQ(q.dropped(), 999u);
    EXPECT_EQ(q.pop(), 1000);
}

TEST(DropOldestQueue, PopSleepsUntilSomethingArrives) {
    DropOldestQueue<int> q(1);
    std::atomic<bool> got_it{false};
    std::jthread consumer([&] { if (q.pop() == 7) got_it = true; });
    std::this_thread::sleep_for(50ms);
    EXPECT_FALSE(got_it);   // nothing to take yet: still asleep
    q.push(7);
    consumer.join();
    EXPECT_TRUE(got_it);
}

TEST(DropOldestQueue, CloseLetsTheConsumerFinish) {
    DropOldestQueue<int> q(3);
    q.push(1);
    q.push(2);
    q.close();
    EXPECT_FALSE(q.push(3));   // refused, and not counted as thrown out
    EXPECT_EQ(q.pop(), 1);
    EXPECT_EQ(q.pop(), 2);
    EXPECT_EQ(q.pop(), std::nullopt);
    EXPECT_EQ(q.dropped(), 0u);
}

TEST(DropOldestQueue, CloseWakesASleepingConsumer) {
    DropOldestQueue<int> q(1);
    std::atomic<bool> went_home{false};
    {
        std::jthread consumer([&] { if (!q.pop()) went_home = true; });
        std::this_thread::sleep_for(50ms);
        q.close();
    }   // joins; this would freeze if close() didn't wake the consumer
    EXPECT_TRUE(went_home);
}

TEST(DropOldestQueue, WorksWithMoveOnlyItems) {
    DropOldestQueue<std::unique_ptr<int>> q(1);   // unique_ptr can't be copied: the queue must move
    q.push(std::make_unique<int>(1));
    q.push(std::make_unique<int>(2));             // throws out (and frees) the first one
    auto item = q.pop();
    ASSERT_TRUE(item.has_value());
    EXPECT_EQ(**item, 2);
}

TEST(DropOldestQueue, ZeroCapacityIsRejected) {
    EXPECT_THROW(DropOldestQueue<int>(0), std::invalid_argument);
}

// Fast producer, slow consumer, 200,000 numbers in order.
// What arrives must still be in order with no repeats, the very last number must arrive,
// and   arrived + thrown out = sent   exactly.
TEST(DropOldestQueue, FastProducerSlowConsumerLosesNothingSilently) {
    constexpr int kSent = 200'000;
    DropOldestQueue<int> q(4);
    std::vector<int> arrived;   // only the consumer touches this until it is joined

    {
        std::jthread consumer([&] {
            while (auto item = q.pop()) {
                arrived.push_back(*item);
                if (arrived.size() % 100 == 0) std::this_thread::sleep_for(100us);   // the slow part
            }
        });
        for (int i = 0; i < kSent; ++i) q.push(i);
        q.close();
    }   // consumer has taken everything that was left, then stopped

    int out_of_order = 0;
    for (std::size_t i = 1; i < arrived.size(); ++i)
        if (arrived[i] <= arrived[i - 1]) ++out_of_order;

    EXPECT_EQ(out_of_order, 0);
    ASSERT_FALSE(arrived.empty());
    EXPECT_EQ(arrived.back(), kSent - 1);   // the newest is never thrown out
    EXPECT_GT(q.dropped(), 0u);             // the consumer really was too slow
    EXPECT_EQ(arrived.size() + q.dropped(), static_cast<std::size_t>(kSent));
}
