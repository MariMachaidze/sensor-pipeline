#pragma once
// Step 14: a counter with room for several plates.
// Many producers (cooks) push, many consumers (waiters) pop.
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <optional>
#include <queue>
#include <stdexcept>
#include <utility>

namespace robot {

template <typename T>
class BoundedQueue {
public:
    explicit BoundedQueue(std::size_t capacity) : capacity_(capacity) {
        if (capacity == 0) throw std::invalid_argument("BoundedQueue needs room for at least 1 item");
    }

    // Cook: sleeps while the counter is full. Returns false if we are closed (item not added).
    bool push(T item) {
        {
            std::unique_lock<std::mutex> lock(m_);
            not_full_.wait(lock, [this] { return closed_ || items_.size() < capacity_; });
            if (closed_) return false;
            items_.push(std::move(item));
        }
        not_empty_.notify_one();   // one new plate: wake one waiter
        return true;
    }

    // Waiter: sleeps while the counter is empty. Returns nothing only when closed AND empty.
    std::optional<T> pop() {
        std::optional<T> item;
        {
            std::unique_lock<std::mutex> lock(m_);
            not_empty_.wait(lock, [this] { return closed_ || !items_.empty(); });
            if (items_.empty()) return std::nullopt;   // woken by close(), and nothing is left
            item = std::move(items_.front());
            items_.pop();
        }
        not_full_.notify_one();    // one free place: wake one cook
        return item;
    }

    // No new plates from now on. Plates already on the counter can still be taken.
    void close() {
        {
            std::lock_guard<std::mutex> lock(m_);
            closed_ = true;
        }
        not_empty_.notify_all();   // everybody must wake up and see that we are closed
        not_full_.notify_all();
    }

private:
    const std::size_t capacity_;
    std::mutex m_;                        // protects items_ and closed_
    std::queue<T> items_;
    bool closed_ = false;
    std::condition_variable not_empty_;   // waiters sleep here
    std::condition_variable not_full_;    // cooks sleep here
};

}  // namespace robot
