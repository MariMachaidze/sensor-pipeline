#pragma once
// The thinking part of the detector. No ROS in here, so it's easy to test.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

// The space the robot is about to drive through, in metres, seen from the LiDAR.
// x = forward, y = left, z = up. The LiDAR is about 0.5 m above the floor.
struct Path {
    float min_x = 0.35f;        // where the robot's front is
    float half_width = 0.35f;   // further left or right is beside us (the walls)
    float min_z = -0.40f;       // lower is the floor
    float max_z = 0.60f;        // higher is above the robot
};

inline bool in_path(const Path& path, float x, float y, float z) {
    return x > path.min_x && std::abs(y) < path.half_width && z > path.min_z && z < path.max_z;
}

// Distance to the nearest obstacle. One or two stray points are noise, so we
// skip the closest ones and take the min_points-th. Too few points = path is empty.
inline float nearest_obstacle(std::vector<float> distances, std::size_t min_points) {
    if (min_points == 0 || distances.size() < min_points)
        return std::numeric_limits<float>::infinity();
    auto nth = distances.begin() + static_cast<std::ptrdiff_t>(min_points - 1);
    std::nth_element(distances.begin(), nth, distances.end());   // faster than sorting everything
    return *nth;
}

// Decides stop or go. Needs the same answer several scans in a row before it changes its mind.
class StopDecider {
public:
    StopDecider(float stop_distance, float go_distance, int scans_needed)
        : stop_distance_(stop_distance), go_distance_(go_distance), scans_needed_(scans_needed) {}

    bool update(float distance) {
        // Stopped: go only when it's further than go_distance. Going: stop when closer than stop_distance.
        const bool wants_change = stopped_ ? distance > go_distance_ : distance < stop_distance_;
        in_a_row_ = wants_change ? in_a_row_ + 1 : 0;
        if (in_a_row_ >= scans_needed_) {
            stopped_ = !stopped_;
            in_a_row_ = 0;
        }
        return stopped_;
    }

    // After a gap in the data we know nothing about the path anymore: start again from STOP
    // (fail-safe). Found in step 14: after a replay gap the old "GO" let the robot drive for
    // one scan with people 1.19 m away.
    void reset() {
        stopped_ = true;
        in_a_row_ = 0;
    }

private:
    float stop_distance_;
    float go_distance_;
    int scans_needed_;
    int in_a_row_ = 0;
    bool stopped_ = true;   // safe start: don't move until we know the path is free
};
