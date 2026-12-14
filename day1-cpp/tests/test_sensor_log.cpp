#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "robot/sensor_log.hpp"

using robot::Millis;
using robot::SensorLog;

// Known input: readings at 0, 100, 200, 300 ms with values 10, 20, 30, 40.
static SensorLog four_readings() {
    SensorLog log;
    log.add("lidar_temp", Millis(0), 10);
    log.add("lidar_temp", Millis(100), 20);
    log.add("lidar_temp", Millis(200), 30);
    log.add("lidar_temp", Millis(300), 40);
    return log;
}

TEST(SensorLog, RangeIncludesBothEnds) {  // prediction 2
    auto s = four_readings().stats("lidar_temp", Millis(100), Millis(200));
    ASSERT_TRUE(s.has_value());
    EXPECT_EQ(s->count, 2u);
    EXPECT_DOUBLE_EQ(s->avg, 25.0);
    EXPECT_DOUBLE_EQ(s->min, 20.0);
    EXPECT_DOUBLE_EQ(s->max, 30.0);
}

TEST(SensorLog, WholeRange) {
    auto s = four_readings().stats("lidar_temp", Millis(0), Millis(300));
    ASSERT_TRUE(s.has_value());
    EXPECT_EQ(s->count, 4u);
    EXPECT_DOUBLE_EQ(s->avg, 25.0);
    EXPECT_DOUBLE_EQ(s->min, 10.0);
    EXPECT_DOUBLE_EQ(s->max, 40.0);
}

TEST(SensorLog, RangeBetweenReadings) {
    auto s = four_readings().stats("lidar_temp", Millis(50), Millis(150));  // only the 100 ms one
    ASSERT_TRUE(s.has_value());
    EXPECT_EQ(s->count, 1u);
    EXPECT_DOUBLE_EQ(s->avg, 20.0);
}

TEST(SensorLog, EmptyRangeGivesNoStats) {  // prediction 3: "no readings", not 0 and not a crash
    EXPECT_FALSE(four_readings().stats("lidar_temp", Millis(400), Millis(500)).has_value());
}

TEST(SensorLog, UnknownSensorGivesNoStats) {
    EXPECT_FALSE(four_readings().stats("camera_temp", Millis(0), Millis(300)).has_value());
}

TEST(SensorLog, ReadingsAddedOutOfOrderStillWork) {
    SensorLog log;
    log.add("imu_temp", Millis(200), 30);  // late reading arrives first
    log.add("imu_temp", Millis(100), 20);
    auto s = log.stats("imu_temp", Millis(100), Millis(100));
    ASSERT_TRUE(s.has_value());
    EXPECT_DOUBLE_EQ(s->avg, 20.0);
}

TEST(SensorLog, SensorsAreKeptSeparate) {
    SensorLog log = four_readings();
    log.add("imu_temp", Millis(100), 99);
    EXPECT_DOUBLE_EQ(log.stats("lidar_temp", Millis(100), Millis(100))->avg, 20.0);
    EXPECT_DOUBLE_EQ(log.stats("imu_temp", Millis(100), Millis(100))->avg, 99.0);
    EXPECT_EQ(log.sensors(), (std::vector<std::string>{"imu_temp", "lidar_temp"}));  // sorted
}

TEST(SensorLog, CsvSaveThenLoadGivesSameAnswers) {
    std::string path = (std::filesystem::temp_directory_path() / "readings_test.csv").string();
    four_readings().save_csv(path);
    SensorLog loaded;
    loaded.load_csv(path);
    auto s = loaded.stats("lidar_temp", Millis(100), Millis(200));
    ASSERT_TRUE(s.has_value());
    EXPECT_EQ(s->count, 2u);
    EXPECT_DOUBLE_EQ(s->avg, 25.0);
    std::filesystem::remove(path);
}

TEST(SensorLog, BrokenCsvLineThrows) {
    std::string path = (std::filesystem::temp_directory_path() / "broken_test.csv").string();
    std::ofstream(path) << "time_ms,sensor,value\n0,lidar_temp,41.5\nabc,lidar_temp,oops\n";
    SensorLog log;
    EXPECT_THROW(log.load_csv(path), std::runtime_error);
    std::filesystem::remove(path);
}

TEST(SensorLog, MapKeepsKeysSorted) {  // prediction 1
    std::map<std::string, int> m{{"lidar", 1}, {"camera", 2}, {"imu", 3}};
    EXPECT_EQ(m.begin()->first, "camera");
}

// prediction 4, checked by the compiler
static_assert((std::chrono::seconds(2) + std::chrono::milliseconds(500)).count() == 2500);
