#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace detector {

// The value that p percent of the values are below. p = 50: the median (the middle one),
// p = 95: only 1 in 20 was slower. Takes a copy, because it has to sort.
inline double percentile(std::vector<double> values, double p) {
    if (values.empty()) return 0;
    std::sort(values.begin(), values.end());
    const auto i = static_cast<std::size_t>(std::lround(p / 100.0 * static_cast<double>(values.size() - 1)));
    return values[i];
}

}  // namespace detector
