// Predictions 1 and 3.
#include <iostream>
#include <memory>

#include "robot/unique_ptr.hpp"

struct Frame {
    int width = 640;
};

int main() {
    std::cout << "raw pointer Frame*:         " << sizeof(Frame*) << " bytes\n";
    std::cout << "std::unique_ptr<Frame>:     " << sizeof(std::unique_ptr<Frame>) << " bytes\n";
    std::cout << "robot::UniquePtr<Frame>:    " << sizeof(robot::UniquePtr<Frame>) << " bytes\n";

    std::cout << "making two owners of the same Frame..." << std::endl;
    Frame* raw = new Frame;
    {
        robot::UniquePtr<Frame> a(raw);
        robot::UniquePtr<Frame> b(raw);  // BUG: a second owner of the same object
    }  // b deletes the Frame, then a deletes it AGAIN
    std::cout << "end of program" << std::endl;
    return 0;
}
