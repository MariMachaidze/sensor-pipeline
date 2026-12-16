#pragma once
// Step 13: the "counter" where the lidar leaves a scan and the planner picks it up.
#include <condition_variable>
#include <mutex>
#include <optional>
#include <stop_token>

namespace robot {

class ScanBox {
public:
    // Lidar (the cook): put the scan down, then ring the bell.
    void put(int scan) {
        {
            std::lock_guard<std::mutex> lock(m_);
            scan_ = scan;
            has_scan_ = true;
        }                      // unlock first, so the planner can get in right away
        bell_.notify_one();
    }

    // Planner (the waiter): sleep until there is a scan, then take it.
    int take() {
        std::unique_lock<std::mutex> lock(m_);             // unique_lock: wait() must unlock and relock
        bell_.wait(lock, [this] { return has_scan_; });    // look first; if empty, sleep until the bell
        has_scan_ = false;
        return scan_;
    }

    // Same, but it also wakes up when this thread is asked to stop.
    // Returns an empty optional if we are closing and there is no scan left.
    std::optional<int> take(std::stop_token stop) {
        std::unique_lock<std::mutex> lock(m_);
        bool got_scan = bell_.wait(lock, stop, [this] { return has_scan_; });
        if (!got_scan) return std::nullopt;                // woken by the "closed" sign, not by food
        has_scan_ = false;
        return scan_;
    }

private:
    std::mutex m_;                       // protects the two variables below
    int scan_ = 0;
    bool has_scan_ = false;              // the food on the counter: it stays there
    std::condition_variable_any bell_;   // the bell: not remembered (_any can also watch a stop_token)
};

}  // namespace robot
