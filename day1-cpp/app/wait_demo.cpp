// Step 13, part 1: waiting for a scan.
// Usage: ./wait_demo busy | bell | early-look | early-no-look
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <string>
#include <thread>

#include "robot/scan_box.hpp"

using namespace std::chrono_literals;

// Waiter A: keeps asking "ready? ready? ready?"
void busy() {
    std::atomic<bool> has_scan{false};   // atomic, so that asking is not a data race
    std::thread lidar([&] { std::this_thread::sleep_for(2s); has_scan = true; });
    while (!has_scan) { }
    lidar.join();
    std::printf("busy: got the scan\n");
}

// Waiter B: sleeps until the bell rings.
void bell() {
    robot::ScanBox box;
    std::thread lidar([&] { std::this_thread::sleep_for(2s); box.put(42); });
    int scan = box.take();
    lidar.join();
    std::printf("bell: got scan %d\n", scan);
}

// The bell rings BEFORE the planner arrives. The planner looks at the counter first.
void early_look() {
    robot::ScanBox box;
    std::thread lidar([&] { box.put(42); });
    lidar.join();                        // the lidar is completely finished
    std::printf("early-look: got scan %d\n", box.take());
}

// Same, but the planner does NOT look: it only listens for the bell.
void early_no_look() {
    std::mutex m;
    std::condition_variable bell;
    std::thread lidar([&] { bell.notify_one(); });
    lidar.join();
    std::unique_lock<std::mutex> lock(m);
    // A real program would use wait(lock) and could sleep forever. We give up after 3 s.
    if (bell.wait_for(lock, 3s) == std::cv_status::timeout)
        std::printf("early-no-look: heard nothing for 3 s, gave up\n");
    else
        std::printf("early-no-look: woke up\n");
}

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    auto start = std::chrono::steady_clock::now();
    std::clock_t cpu_start = std::clock();   // CPU time this program has used

    if (mode == "busy") busy();
    else if (mode == "bell") bell();
    else if (mode == "early-look") early_look();
    else if (mode == "early-no-look") early_no_look();
    else {
        std::printf("usage: wait_demo busy | bell | early-look | early-no-look\n");
        return 1;
    }

    double cpu_ms = 1000.0 * static_cast<double>(std::clock() - cpu_start) / CLOCKS_PER_SEC;
    double wall_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::printf("  waited %.0f ms, CPU worked %.1f ms\n", wall_ms, cpu_ms);
}
