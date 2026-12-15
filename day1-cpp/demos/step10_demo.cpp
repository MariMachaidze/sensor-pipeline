// Step 10: predictions 2 and 3, plus slicing.
#include <cstdio>
#include <string>
#include <vector>

// ---- Prediction 2: what does `virtual` cost in size? ----
struct Plain {
    double x;
};
struct WithVirtual {
    double x;
    virtual void f() {}
};

// ---- Prediction 3 and slicing: a base class you CAN create (unlike our Sensor) ----
struct BasicSensor {
    virtual ~BasicSensor() = default;
    virtual std::string name() const { return "generic sensor"; }  // virtual
    std::string label() const { return "generic sensor"; }         // NOT virtual
};

struct BasicLidar : BasicSensor {
    std::vector<double> ranges = std::vector<double>(360, 2.0);
    std::string name() const override { return "lidar"; }
    std::string label() const { return "lidar"; }  // hides the base version, but isn't virtual
};

int main() {
    std::printf("== Prediction 2: size\n");
    std::printf("Plain {double}:           %zu bytes\n", sizeof(Plain));
    std::printf("WithVirtual {double + f}: %zu bytes\n\n", sizeof(WithVirtual));

    BasicLidar lidar;

    std::printf("== Prediction 3: calling through a base pointer\n");
    BasicSensor* p = &lidar;
    std::printf("p->name()   (virtual):     %s\n", p->name().c_str());
    std::printf("p->label()  (NOT virtual): %s\n\n", p->label().c_str());

    std::printf("== Slicing\n");
    BasicSensor& ref = lidar;  // a label on the real lidar: NOT sliced
    BasicSensor copy = lidar;  // a COPY into a Sensor-shaped box: SLICED
    std::printf("ref.name():  %s   <- still the lidar\n", ref.name().c_str());
    std::printf("copy.name(): %s   <- the lidar part was cut off\n", copy.name().c_str());
    std::printf("sizeof(BasicLidar) = %zu bytes, sizeof(copy) = %zu bytes\n", sizeof(lidar),
                sizeof(copy));
    return 0;
}
