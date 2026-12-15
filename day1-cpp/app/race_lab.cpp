// Step 11: run the three counters, 5 times each, and time them.
// Usage: ./race_lab            -> all three versions
//        ./race_lab broken     -> only one version (handy for TSan)
#include <chrono>
#include <cstdio>
#include <string>

#include "robot/counter_race.hpp"

int main(int argc, char** argv) {
    const int threads = 4;
    const long per_thread = 1'000'000;
    const std::string only = argc > 1 ? argv[1] : "";

    struct Version { const char* name; long (*fn)(int, long); };
    const Version versions[] = {
        {"broken", robot::count_broken},
        {"mutex",  robot::count_mutex},
        {"atomic", robot::count_atomic},
    };

    std::printf("%d threads x %ld = %ld expected\n\n", threads, per_thread, threads * per_thread);
    for (const auto& v : versions) {
        if (!only.empty() && only != v.name) continue;
        std::printf("%-7s", v.name);
        double total_ms = 0;
        for (int run = 0; run < 5; ++run) {
            auto start = std::chrono::steady_clock::now();
            long result = v.fn(threads, per_thread);
            auto end = std::chrono::steady_clock::now();
            total_ms += std::chrono::duration<double, std::milli>(end - start).count();
            std::printf(" %9ld", result);
        }
        std::printf("   avg %7.1f ms\n", total_ms / 5);
    }
}
