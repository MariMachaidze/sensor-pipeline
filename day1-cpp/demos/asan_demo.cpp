#include <chrono>
#include <iostream>
#include <vector>

int main(int argc, char**) {
    // Part 1: normal work, timed, to compare how fast each build is
    std::vector<int> data(20'000'000, 1);
    auto start = std::chrono::steady_clock::now();
    long long sum = 0;
    for (int round = 0; round < 5; ++round)
        for (std::size_t i = 0; i < data.size(); ++i) sum += data[i];
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                  std::chrono::steady_clock::now() - start).count();
    std::cout << "work took " << ms << " ms (sum " << sum << ")\n";

    // Part 2: the planted bug
    int speeds[3] = {10, 20, 30};
    int index = argc + 4;  // = 5 with no arguments. Computed at run time, so the compiler can't spot it
    speeds[index] = 1;     // BUG: the array only has slots 0, 1, 2
    std::cout << "speeds[0] = " << speeds[0] << "\n";
    std::cout << "program finished normally\n";
    return 0;
}
