#include "robot/sensor.hpp"

#include <cmath>
#include <stdexcept>

namespace robot {

using namespace std::chrono_literals;  // lets us write 100ms

Reading FakeLidar::read() {
    Reading r{next_time_, std::vector<double>(kBeams, 2.0)};  // walls 2 m away everywhere
    for (std::size_t deg = 0; deg < kBeams; ++deg)
        if (deg >= 350 || deg <= 10) r.values[deg] = 0.5;  // obstacle straight ahead
    next_time_ += 100ms;                                    // 10 readings per second
    return r;
}

Reading FakeImu::read() {
    double t = std::chrono::duration<double>(next_time_).count();  // seconds
    double wobble = 0.01 * std::sin(10.0 * t);                     // small, but not zero
    Reading r{next_time_, {wobble, -wobble, 9.81 + wobble, 0.0, 0.0, wobble}};
    next_time_ += 10ms;  // 100 readings per second
    return r;
}

Reading MockSensor::read() {
    ++read_count_;
    return Reading{std::chrono::milliseconds(read_count_), values_};
}

std::unique_ptr<Sensor> make_sensor(const std::string& type) {
    if (type == "lidar") return std::make_unique<FakeLidar>();
    if (type == "imu") return std::make_unique<FakeImu>();
    if (type == "mock") return std::make_unique<MockSensor>();
    throw std::invalid_argument("unknown sensor type: '" + type + "' (known: lidar, imu, mock)");
}

}  // namespace robot
