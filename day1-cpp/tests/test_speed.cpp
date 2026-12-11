// A minimal test with no test framework. Step 2 replaces this with GoogleTest.
#include <iostream>

#include "robot/speed.hpp"

int failures = 0;

void check(bool ok, const char* what) {
    std::cout << (ok ? "PASS " : "FAIL ") << what << "\n";
    if (!ok) ++failures;
}

int main() {
    check(robot::clamp_speed(0.5, 1.5) == 0.5, "speed inside the limit stays the same");
    check(robot::clamp_speed(5.0, 1.5) == 1.5, "too fast forward is capped");
    check(robot::clamp_speed(-5.0, 1.5) == -1.5, "too fast backward is capped");
    return failures == 0 ? 0 : 1;  // exit code 0 = all passed
}
