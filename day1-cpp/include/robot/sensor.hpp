#pragma once

#include <chrono>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace robot {

// One reading from any sensor: when it was taken, and its numbers.
struct Reading {
    std::chrono::milliseconds time;
    std::vector<double> values;
};

// The interface: what EVERY sensor can do. It says nothing about how.
class Sensor {
public:
    virtual ~Sensor() = default;  // virtual: deleting through a Sensor* also cleans up the real sensor

    virtual std::string name() const = 0;  // "= 0": pure virtual, every sensor must write its own
    virtual Reading read() = 0;
};

// 360 distances in metres, one per degree, 10 times a second.
// A room 2 m away on every side, plus an obstacle 0.5 m straight ahead (degrees 350..10).
class FakeLidar : public Sensor {
public:
    static constexpr std::size_t kBeams = 360;

    std::string name() const override { return "lidar"; }
    Reading read() override;

private:
    std::chrono::milliseconds next_time_{0};
};

// 6 values, 100 times a second: acceleration x, y, z (m/s^2) and rotation speed x, y, z (rad/s).
// The robot stands still, so z shows gravity (9.81) and the rest wobble a little.
class FakeImu : public Sensor {
public:
    std::string name() const override { return "imu"; }
    Reading read() override;

private:
    std::chrono::milliseconds next_time_{0};
};

// For tests: returns exactly the values it's given, and counts how often it was read.
class MockSensor : public Sensor {
public:
    explicit MockSensor(std::string name = "mock", std::vector<double> values = {1.0})
        : name_(std::move(name)), values_(std::move(values)) {}

    std::string name() const override { return name_; }
    Reading read() override;

    void set_values(std::vector<double> values) { values_ = std::move(values); }
    int read_count() const { return read_count_; }

private:
    std::string name_;
    std::vector<double> values_;
    int read_count_ = 0;
};

// The factory: "lidar", "imu" or "mock" -> a new sensor of that kind.
// Throws std::invalid_argument for a name it doesn't know.
std::unique_ptr<Sensor> make_sensor(const std::string& type);

}  // namespace robot
