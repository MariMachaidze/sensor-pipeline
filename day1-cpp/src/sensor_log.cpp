#include "robot/sensor_log.hpp"

#include <algorithm>
#include <fstream>
#include <numeric>
#include <sstream>
#include <stdexcept>

namespace robot {

void SensorLog::add(const std::string& sensor, Millis time, double value) {
    data_[sensor][time] = value;  // [] creates the sensor's map the first time
}

std::optional<Stats> SensorLog::stats(const std::string& sensor, Millis from, Millis to) const {
    auto found = data_.find(sensor);
    if (found == data_.end()) return std::nullopt;  // never heard of this sensor
    const std::map<Millis, double>& readings = found->second;

    auto first = readings.lower_bound(from);  // first reading with time >= from
    auto last = readings.upper_bound(to);     // first reading with time >  to (one PAST the end)
    if (first == last) return std::nullopt;   // nothing in between: no readings in range

    std::vector<double> values;
    for (auto it = first; it != last; ++it) values.push_back(it->second);  // it->first = time, it->second = value

    double sum = std::accumulate(values.begin(), values.end(), 0.0);
    auto [min_it, max_it] = std::minmax_element(values.begin(), values.end());
    return Stats{values.size(), sum / static_cast<double>(values.size()), *min_it, *max_it};
}

std::vector<std::string> SensorLog::sensors() const {
    std::vector<std::string> names;
    for (const auto& [name, readings] : data_) names.push_back(name);
    return names;
}

void SensorLog::save_csv(const std::string& path) const {
    std::ofstream out(path);
    if (!out) throw std::runtime_error("cannot write " + path);
    out << "time_ms,sensor,value\n";
    for (const auto& [name, readings] : data_)
        for (const auto& [time, value] : readings)
            out << time.count() << ',' << name << ',' << value << '\n';
}

void SensorLog::load_csv(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot read " + path);

    std::string line;
    std::getline(in, line);  // skip the header row
    int line_number = 1;
    while (std::getline(in, line)) {
        ++line_number;
        if (line.empty()) continue;

        std::stringstream row(line);
        std::string time_text, sensor, value_text;
        std::getline(row, time_text, ',');  // read up to the first comma
        std::getline(row, sensor, ',');     // up to the second comma
        std::getline(row, value_text);      // the rest of the line
        try {
            add(sensor, Millis(std::stoll(time_text)), std::stod(value_text));
        } catch (const std::exception&) {
            throw std::runtime_error(path + " line " + std::to_string(line_number) +
                                     " is broken: " + line);
        }
    }
}

}  // namespace robot
