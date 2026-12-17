#pragma once
// Saves rows to a CSV file in its own thread, so a slow disk never holds up the caller.
// No ROS in here, so it's easy to test.
#include <chrono>
#include <cstddef>
#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <string>
#include <thread>

#include "robot/bounded_queue.hpp"   // from Day 1

struct Row {
    double time_s;    // when the scan was measured
    bool stop;
    float distance;
};

class RowWriter {
public:
    // slow_disk: pretend the disk needs this long per row (for the experiment).
    RowWriter(const std::string& path, std::size_t queue_size, std::chrono::milliseconds slow_disk = {})
        : slow_disk_(slow_disk),
          file_(open_or_throw(path)),
          queue_(queue_size),
          thread_([this] { write_rows(); }) {}   // started last, when everything it uses is ready

    ~RowWriter() { finish(); }

    // Producer: hand over a row. Waits only if the queue is full. Returns false after finish().
    bool add(Row row) { return queue_.push(row); }

    // No new rows. Waits until everything in the queue is in the file. Returns the number of rows saved.
    std::size_t finish() {
        queue_.close();
        if (thread_.joinable()) thread_.join();
        return saved_;   // safe to read: the thread is finished
    }

private:
    static std::ofstream open_or_throw(const std::string& path) {
        std::ofstream file(path);
        if (!file) throw std::runtime_error("can't open '" + path + "' for writing");
        file << "time_s,stop,distance_m\n" << std::fixed << std::setprecision(3);
        return file;
    }

    // Consumer: runs in thread_. pop() returns nothing only when the queue is closed AND empty.
    void write_rows() {
        while (auto row = queue_.pop()) {
            std::this_thread::sleep_for(slow_disk_);
            file_ << row->time_s << ',' << row->stop << ',' << row->distance << '\n' << std::flush;
            if (file_) ++saved_;   // count it only if it was really written (the disk can be full)
        }
    }

    // The order matters: members are destroyed from the bottom up.
    // So the thread ends first, then the queue, and the file closes last.
    std::chrono::milliseconds slow_disk_;
    std::size_t saved_ = 0;
    std::ofstream file_;
    robot::BoundedQueue<Row> queue_;
    std::jthread thread_;
};
