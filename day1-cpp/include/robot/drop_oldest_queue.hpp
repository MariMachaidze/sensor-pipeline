#pragma once
// Step 15: a queue for "only fresh data matters" (camera -> detector).
// push() never sleeps: when every seat is taken, the OLDEST item is thrown out
// to make room for the new one. ROS 2 QoS "keep last N" works exactly like this.
// Capacity 1 = "keep only the newest".
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <optional>
#include <queue>
#include <stdexcept>
#include <utility>

namespace robot {

template <typename T>
class DropOldestQueue {
public:
    explicit DropOldestQueue(std::size_t capacity) : capacity_(capacity) {
        if (capacity == 0) throw std::invalid_argument("DropOldestQueue needs room for at least 1 item");
    }

    // Producer (camera): never sleeps. If every seat is taken, the oldest item is thrown out.
    // Returns false only when closed (the item is not added).
    bool push(T item) {
        std::optional<T> thrown_out;   // lives until the end of push(), AFTER the lock is let go
        {
            std::lock_guard<std::mutex> lock(m_);
            if (closed_) return false;
            if (items_.size() == capacity_) {
                thrown_out = std::move(items_.front());
                items_.pop();
                ++dropped_;
            }
            items_.push(std::move(item));
        }
        not_empty_.notify_one();   // one new item: wake the consumer if it is asleep
        return true;
    }   // thrown_out is freed here, outside the lock: freeing a 7 MB picture takes time

    // Consumer (detector): sleeps while empty. Returns nothing only when closed AND empty.
    std::optional<T> pop() {
        std::unique_lock<std::mutex> lock(m_);
        not_empty_.wait(lock, [this] { return closed_ || !items_.empty(); });
        if (items_.empty()) return std::nullopt;   // woken by close(), and nothing is left
        std::optional<T> item(std::move(items_.front()));
        items_.pop();
        return item;   // no bell to ring: nobody ever waits for a free seat
    }

    // No new items from now on. Items already waiting can still be taken.
    void close() {
        {
            std::lock_guard<std::mutex> lock(m_);
            closed_ = true;
        }
        not_empty_.notify_all();
    }

    std::size_t dropped() const {   // how many items were thrown out so far
        std::lock_guard<std::mutex> lock(m_);
        return dropped_;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(m_);
        return items_.size();
    }

private:
    const std::size_t capacity_;
    mutable std::mutex m_;                // protects items_, dropped_ and closed_ (mutable: dropped() is const)
    std::queue<T> items_;
    std::size_t dropped_ = 0;
    bool closed_ = false;
    std::condition_variable not_empty_;   // only the consumer ever sleeps
};

}  // namespace robot
