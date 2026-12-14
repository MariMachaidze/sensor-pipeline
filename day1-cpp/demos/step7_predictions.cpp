// Predictions 1, 3 and 4 of step 7.
#include <chrono>
#include <iostream>
#include <map>
#include <string>

int main() {
    // Prediction 1: insertion order vs map order
    std::map<std::string, int> m;
    m["lidar"] = 1;
    m["camera"] = 2;
    m["imu"] = 3;
    std::cout << "map order:";
    for (const auto& [key, value] : m) std::cout << ' ' << key;
    std::cout << "\n";

    // Prediction 3: average of zero readings, done naively
    double sum = 0.0;
    int count = 0;
    std::cout << "sum / count with 0 readings = " << sum / count << "\n";

    // Prediction 4: adding seconds and milliseconds
    auto d = std::chrono::seconds(2) + std::chrono::milliseconds(500);
    std::cout << "(2 s + 500 ms).count() = " << d.count() << "\n";
    return 0;
}
