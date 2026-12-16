// Step 13, part 2: stopping a planner that is asleep.
// Usage: ./stop_demo ignore | bell-only | stop-token
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>

#include "robot/scan_box.hpp"

using namespace std::chrono_literals;

// The planner only wakes up for a scan. Nobody rings the bell.
void ignore() {
    robot::ScanBox box;
    std::jthread planner([&] { box.take(); });
    std::this_thread::sleep_for(500ms);
    std::printf("closing...\n");
}   // ~jthread: ask to stop, then join

// We ring the bell, but the planner only looks for a scan, not at the "closed" sign.
void bell_only() {
    std::mutex m;
    std::condition_variable bell;
    bool has_scan = false;
    std::jthread planner([&] {
        std::unique_lock<std::mutex> lock(m);
        bell.wait(lock, [&] {
            std::printf("planner looks: %s\n", has_scan ? "a scan" : "no scan, sleep");
            return has_scan;
        });
    });
    std::this_thread::sleep_for(500ms);
    std::printf("closing, ringing the bell...\n");
    planner.request_stop();
    bell.notify_one();
}

// The stop request wakes the planner AND the planner checks for it.
void with_stop_token() {
    robot::ScanBox box;
    std::jthread planner([&](std::stop_token stop) {
        while (auto scan = box.take(stop))
            std::printf("planner got scan %d\n", *scan);
        std::printf("planner: we are closed, going home\n");
    });
    box.put(42);
    std::this_thread::sleep_for(500ms);
    std::printf("closing...\n");
}   // ~jthread: ask to stop (this wakes the planner), then join

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "";

    // Watchdog, like in step 12: if we are still here after 3 s, we are frozen.
    std::thread([] {
        std::this_thread::sleep_for(3s);
        std::printf("FROZEN: still not closed, giving up\n");
        std::fflush(stdout);
        std::_Exit(2);
    }).detach();

    if (mode == "ignore") ignore();
    else if (mode == "bell-only") bell_only();
    else if (mode == "stop-token") with_stop_token();
    else {
        std::printf("usage: stop_demo ignore | bell-only | stop-token\n");
        return 1;
    }
    std::printf("closed cleanly\n");
}
