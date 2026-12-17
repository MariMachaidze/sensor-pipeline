// Step 6's check: no lost rows.
#include <gtest/gtest.h>

#include <chrono>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "alert_logger/row_writer.hpp"

using namespace std::chrono_literals;

namespace {
std::vector<std::string> lines_of(const std::string& path) {
    std::ifstream file(path);
    std::vector<std::string> lines;
    for (std::string line; std::getline(file, line);) lines.push_back(line);
    return lines;
}
}  // namespace

TEST(RowWriter, SavesEveryRowInOrder) {
    const std::string path = ::testing::TempDir() + "all_rows.csv";
    constexpr int kRows = 10'000;
    {
        RowWriter writer(path, 16);   // tiny queue: it's full most of the time
        for (int i = 0; i < kRows; ++i) ASSERT_TRUE(writer.add({static_cast<double>(i), i % 2 == 0, 1.5f}));
    }   // the destructor finishes the work
    const auto lines = lines_of(path);
    ASSERT_EQ(lines.size(), kRows + 1u);   // + the header line
    EXPECT_EQ(lines[0], "time_s,stop,distance_m");
    for (int i = 0; i < kRows; ++i)
        ASSERT_EQ(lines[i + 1], std::to_string(i) + ".000," + (i % 2 == 0 ? "1" : "0") + ",1.500");
}

TEST(RowWriter, RowsStillInTheQueueAreSavedAtTheEnd) {
    const std::string path = ::testing::TempDir() + "slow_disk.csv";
    RowWriter writer(path, 100, 10ms);
    for (int i = 0; i < 20; ++i) writer.add({static_cast<double>(i), false, 1.0f});
    EXPECT_LT(lines_of(path).size(), 21u);   // the disk is slow: not everything is there yet
    EXPECT_EQ(writer.finish(), 20u);
    EXPECT_EQ(lines_of(path).size(), 21u);
}

TEST(RowWriter, RefusesRowsAfterFinish) {
    RowWriter writer(::testing::TempDir() + "closed.csv", 10);
    writer.finish();
    EXPECT_FALSE(writer.add({0.0, false, 1.0f}));
}

TEST(RowWriter, BadPathThrowsAndDoesNotFreeze) {
    EXPECT_THROW(RowWriter("/no/such/folder/x.csv", 10), std::runtime_error);
}
