// Usage: sensor_stats <file.csv> <sensor> <from_ms> <to_ms>
// Example: sensor_stats data/sample_readings.csv lidar_temp 0 5000
#include <exception>
#include <iostream>
#include <string>

#include "robot/sensor_log.hpp"

int main(int argc, char* argv[]) {
    if (argc != 5) {
        std::cerr << "usage: sensor_stats <file.csv> <sensor> <from_ms> <to_ms>\n";
        return 1;
    }
    try {
        robot::SensorLog log;
        log.load_csv(argv[1]);
        std::string sensor = argv[2];
        robot::Millis from(std::stoll(argv[3]));
        robot::Millis to(std::stoll(argv[4]));

        std::optional<robot::Stats> s = log.stats(sensor, from, to);
        if (!s) {  // the optional is empty
            std::cout << "no readings for " << sensor << " between " << from.count() << " and "
                      << to.count() << " ms\n";
            return 0;
        }
        std::cout << sensor << " from " << from.count() << " to " << to.count() << " ms: "
                  << s->count << " readings, avg " << s->avg << ", min " << s->min << ", max "
                  << s->max << "\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
}
