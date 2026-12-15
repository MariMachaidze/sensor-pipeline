#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <type_traits>
#include <vector>

#include "robot/sensor.hpp"

using namespace robot;
using namespace std::chrono_literals;

// Checked by the compiler.
static_assert(std::is_abstract_v<Sensor>, "Sensor can't be created on its own");  // prediction 1
static_assert(std::has_virtual_destructor_v<Sensor>, "deleting through Sensor* must be safe");

TEST(SensorFactory, MakesTheRightSensor) {
    EXPECT_EQ(make_sensor("lidar")->name(), "lidar");
    EXPECT_EQ(make_sensor("imu")->name(), "imu");
    EXPECT_EQ(make_sensor("mock")->name(), "mock");
}

TEST(SensorFactory, UnknownNameThrows) {  // prediction 5
    EXPECT_THROW(make_sensor("sonar"), std::invalid_argument);
}

TEST(FakeLidar, Gives360DistancesWithObstacleAhead) {
    FakeLidar lidar;
    Reading r = lidar.read();
    ASSERT_EQ(r.values.size(), 360u);
    EXPECT_DOUBLE_EQ(r.values[0], 0.5);    // straight ahead: obstacle
    EXPECT_DOUBLE_EQ(r.values[90], 2.0);   // to the side: wall
    EXPECT_DOUBLE_EQ(r.values[180], 2.0);  // behind: wall
}

TEST(FakeLidar, TimeAdvances100msPerReading) {
    FakeLidar lidar;
    EXPECT_EQ(lidar.read().time, 0ms);
    EXPECT_EQ(lidar.read().time, 100ms);
}

TEST(FakeImu, GivesSixValuesWithGravity) {
    FakeImu imu;
    imu.read();
    Reading r = imu.read();
    ASSERT_EQ(r.values.size(), 6u);
    EXPECT_NEAR(r.values[2], 9.81, 0.02);  // z: gravity
    EXPECT_EQ(r.time, 10ms);
}

TEST(MockSensor, ReturnsExactlyWhatItIsToldAndCounts) {
    MockSensor mock("test_sensor", {1.0, 2.0});
    EXPECT_EQ(mock.read().values, (std::vector<double>{1.0, 2.0}));
    mock.set_values({7.0});
    EXPECT_EQ(mock.read().values, (std::vector<double>{7.0}));
    EXPECT_EQ(mock.read_count(), 2);
}

TEST(Polymorphism, OneLoopRunsEachSensorsOwnRead) {  // prediction 3
    std::vector<std::unique_ptr<Sensor>> sensors;
    sensors.push_back(make_sensor("lidar"));
    sensors.push_back(make_sensor("imu"));
    std::vector<std::size_t> sizes;
    for (auto& s : sensors) sizes.push_back(s->read().values.size());  // same line, different sensors
    EXPECT_EQ(sizes, (std::vector<std::size_t>{360, 6}));

    Sensor* s = sensors[0].get();
    EXPECT_EQ(s->name(), "lidar");  // a Sensor* to a lidar still calls the LIDAR's name()
}
