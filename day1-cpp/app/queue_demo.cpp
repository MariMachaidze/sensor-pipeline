// Step 14: the three predictions.
// Usage: ./queue_demo full | close | bells
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "robot/bounded_queue.hpp"

using namespace std::chrono_literals;

// Prediction 1: room for 3, the cook pushes 5, and the waiter only comes after 1 second.
void full() {
    robot::BoundedQueue<int> q(3);
    auto start = std::chrono::steady_clock::now();
    auto ms = [&] {
        return static_cast<int>(std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - start).count());
    };
    std::jthread cook([&] {
        for (int plate = 1; plate <= 5; ++plate) {
            q.push(plate);
            std::printf("%5d ms  cook:   plate %d is on the counter\n", ms(), plate);
        }
        q.close();
    });
    std::this_thread::sleep_for(1s);
    std::printf("%5d ms  waiter: arrives\n", ms());
    while (auto plate = q.pop()) {
        std::printf("%5d ms  waiter: got plate %d\n", ms(), *plate);
        std::this_thread::sleep_for(200ms);
    }
}

// Prediction 2: close with 2 plates left, then pop 3 times.
void close_with_plates() {
    robot::BoundedQueue<int> q(3);
    q.push(1);
    q.push(2);
    q.close();
    for (int i = 1; i <= 3; ++i) {
        auto plate = q.pop();
        if (plate) std::printf("pop %d: plate %d\n", i, *plate);
        else       std::printf("pop %d: nothing, we are closed\n", i);
    }
    std::printf("push after close: %s\n", q.push(3) ? "accepted" : "refused");
}

// Prediction 3: 4 sleeping waiters, then we close with notify_one or notify_all.
void bells() {
    for (bool ring_all : {false, true}) {
        std::mutex m;
        std::condition_variable bell;
        bool closed = false;
        int went_home = 0;

        std::vector<std::jthread> waiters;
        for (int i = 0; i < 4; ++i)
            waiters.emplace_back([&] {
                std::unique_lock<std::mutex> lock(m);
                bell.wait(lock, [&] { return closed; });
                ++went_home;
            });
        std::this_thread::sleep_for(300ms);   // let them all fall asleep

        {
            std::lock_guard<std::mutex> lock(m);
            closed = true;
        }
        if (ring_all) bell.notify_all();
        else          bell.notify_one();
        std::this_thread::sleep_for(1s);

        {
            std::lock_guard<std::mutex> lock(m);
            std::printf("%s: %d of 4 went home, %d still asleep\n",
                        ring_all ? "notify_all" : "notify_one", went_home, 4 - went_home);
        }
        bell.notify_all();   // rescue the sleepers, so the demo can end
    }
}

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "full") full();
    else if (mode == "close") close_with_plates();
    else if (mode == "bells") bells();
    else {
        std::printf("usage: queue_demo full | close | bells\n");
        return 1;
    }
}
