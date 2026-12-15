// Step 10, prediction 4: a base class WITHOUT a virtual destructor.
#include <cstdio>
#include <string>
#include <vector>

struct BadSensor {
    ~BadSensor() { std::printf("  ~BadSensor ran\n"); }  // BUG: not virtual
    virtual std::string name() const { return "bad sensor"; }
};

struct BadLidar : BadSensor {
    std::vector<double> ranges = std::vector<double>(360, 2.0);  // 2,880 bytes on the heap
    ~BadLidar() { std::printf("  ~BadLidar ran (its 360 ranges freed)\n"); }
    std::string name() const override { return "lidar"; }
};

int main() {
    std::printf("deleting a BadLidar through a BadSensor*:\n");
    BadSensor* s = new BadLidar;
    delete s;  // which destructors run?
    std::printf("end of program\n");
    return 0;
}
