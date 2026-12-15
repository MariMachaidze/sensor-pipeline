#pragma once
// Step 12: two threads, two locks. Lock them in the wrong order -> deadlock.
#include <mutex>

namespace robot {

// The shared robot data, each part with its own lock.
struct RobotState {
    std::mutex map_lock;
    std::mutex pose_lock;
    long updates = 0;   // only changed while holding BOTH locks
};

enum class LockStyle {
    Opposite,   // BROKEN: planner locks map->pose, localizer locks pose->map
    Ordered,    // FIX 1: both threads lock map first, then pose
    Scoped,     // FIX 2: std::scoped_lock takes both at once
};

// Planner thread: needs the map AND the pose.
inline void planner(RobotState& s, long rounds, LockStyle style) {
    for (long i = 0; i < rounds; ++i) {
        if (style == LockStyle::Scoped) {
            std::scoped_lock both(s.map_lock, s.pose_lock);   // all or nothing
            ++s.updates;
        } else {
            std::lock_guard<std::mutex> a(s.map_lock);        // 1st: map
            std::lock_guard<std::mutex> b(s.pose_lock);       // 2nd: pose
            ++s.updates;
        }
    }
}

// Localizer thread: also needs both, but in the broken version takes pose FIRST.
inline void localizer(RobotState& s, long rounds, LockStyle style) {
    for (long i = 0; i < rounds; ++i) {
        if (style == LockStyle::Scoped) {
            std::scoped_lock both(s.pose_lock, s.map_lock);   // order written doesn't matter
            ++s.updates;
        } else if (style == LockStyle::Opposite) {
            std::lock_guard<std::mutex> a(s.pose_lock);       // 1st: pose  <- opposite order!
            std::lock_guard<std::mutex> b(s.map_lock);        // 2nd: map
            ++s.updates;
        } else {
            std::lock_guard<std::mutex> a(s.map_lock);        // same order as planner
            std::lock_guard<std::mutex> b(s.pose_lock);
            ++s.updates;
        }
    }
}

}  // namespace robot
