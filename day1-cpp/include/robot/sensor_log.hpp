#pragma once

#include <chrono>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace robot {

using Millis = std::chrono::milliseconds;  // time since the robot started

struct Stats {
    std::size_t count;
    double avg;
    double min;
    double max;
};

// Time-stamped readings from many sensors.
class SensorLog {
public:
    void add(const std::string& sensor, Millis time, double value);

    // Stats for readings with from <= time <= to.
    // Empty (std::nullopt) if there are no readings in that range.
    std::optional<Stats> stats(const std::string& sensor, Millis from, Millis to) const;

    std::vector<std::string> sensors() const;  // sensor names, sorted

    void save_csv(const std::string& path) const;
    void load_csv(const std::string& path);  // throws on a broken line

private:
    // sensor name -> (time -> value). Both maps stay sorted by key.
    std::map<std::string, std::map<Millis, double>> data_;
};

}  // namespace robot
