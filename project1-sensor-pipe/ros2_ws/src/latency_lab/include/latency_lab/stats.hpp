#pragma once
// Day 2 step 10: turn a list of delays into three numbers.
#include <algorithm>
#include <cstddef>
#include <numeric>
#include <vector>

namespace latency_lab {

struct Summary {
    std::size_t count = 0;
    double average = 0;
    double median = 0;   // the middle value: half the delays are smaller, half bigger
    double worst = 0;    // the slowest one; robots care about this most
};

// Takes the list by value (a copy) because sorting would scramble the caller's order.
inline Summary summarize(std::vector<double> delays) {
    Summary s;
    s.count = delays.size();
    if (delays.empty()) return s;
    s.average = std::accumulate(delays.begin(), delays.end(), 0.0) / static_cast<double>(delays.size());
    std::sort(delays.begin(), delays.end());
    s.median = delays[delays.size() / 2];
    s.worst = delays.back();
    return s;
}

}  // namespace latency_lab
