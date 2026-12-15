#pragma once
// Step 11: many threads add 1 to ONE shared counter.
// Three versions: broken (no protection), mutex, atomic.
#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

namespace robot {

// Starts `threads` threads, each runs `work()` once, then waits for all of them.
template <typename Work>
void run_in_threads(int threads, Work work) {
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; ++t)
        pool.emplace_back(work);          // thread starts running work() right now
    for (auto& th : pool)
        th.join();                        // wait until that thread is finished
}

// BROKEN: two threads can do read-add-write at the same time -> updates get lost.
inline long count_broken(int threads, long per_thread) {
    long count = 0;
    run_in_threads(threads, [&] {
        for (long i = 0; i < per_thread; ++i)
            ++count;                      // DATA RACE: read, add, write are 3 separate steps
    });
    return count;
}

// MUTEX: only one thread at a time may be inside the { } block.
inline long count_mutex(int threads, long per_thread) {
    long count = 0;
    std::mutex m;
    run_in_threads(threads, [&] {
        for (long i = 0; i < per_thread; ++i) {
            std::lock_guard<std::mutex> lock(m);   // lock here (wait if someone else has it)
            ++count;
        }                                          // unlock here (lock_guard destructor)
    });
    return count;
}

// ATOMIC: the CPU does read-add-write as ONE unbreakable step.
inline long count_atomic(int threads, long per_thread) {
    std::atomic<long> count{0};
    run_in_threads(threads, [&] {
        for (long i = 0; i < per_thread; ++i)
            ++count;                      // one indivisible instruction (ldadd on arm64)
    });
    return count.load();
}

}  // namespace robot
