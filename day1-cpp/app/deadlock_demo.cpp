// Step 12: run planner + localizer at the same time and see if they freeze.
// Usage: ./deadlock_demo opposite|ordered|scoped [hang]
//        ./deadlock_demo opposite one-at-a-time    (no overlap: can't freeze; for TSan)
//   hang = when frozen, stay frozen (so you can attach lldb) instead of exiting
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <unistd.h>

#include "robot/two_locks.hpp"

using namespace std::chrono;

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "opposite";
    const std::string extra = argc > 2 ? argv[2] : "";
    const long rounds = 100'000;

    robot::LockStyle style = mode == "ordered" ? robot::LockStyle::Ordered
                           : mode == "scoped"  ? robot::LockStyle::Scoped
                                               : robot::LockStyle::Opposite;
    robot::RobotState state;

    if (extra == "one-at-a-time") {   // planner thread finishes, THEN localizer thread starts
        std::thread([&] { robot::planner(state, rounds, style); }).join();
        std::thread([&] { robot::localizer(state, rounds, style); }).join();
        std::printf("%s one-at-a-time: done, updates=%ld\n", mode.c_str(), state.updates);
        return 0;
    }

    std::atomic<int> finished{0};
    auto start = steady_clock::now();
    std::thread a([&] { robot::planner(state, rounds, style);   ++finished; });
    std::thread b([&] { robot::localizer(state, rounds, style); ++finished; });

    // Watchdog: give them 2 seconds (normally they need a few milliseconds).
    while (finished < 2 && steady_clock::now() - start < seconds(2))
        std::this_thread::sleep_for(milliseconds(1));

    if (finished < 2) {
        std::printf("%-8s DEADLOCK after 2 s (pid %d, threads finished: %d)\n",
                    mode.c_str(), getpid(), finished.load());
        if (extra == "hang") {
            std::printf("staying frozen; attach with: lldb -p %d\n", getpid());
            std::fflush(stdout);
            a.join();   // waits forever, like the real frozen robot
        }
        std::fflush(stdout);  // _Exit skips flushing, so print the text out first
        std::_Exit(2);        // can't join stuck threads, so leave without cleanup
    }
    a.join();
    b.join();
    double ms = duration<double, std::milli>(steady_clock::now() - start).count();
    std::printf("%-8s ok   updates=%ld   %.1f ms\n", mode.c_str(), state.updates, ms);
}
