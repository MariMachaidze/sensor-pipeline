// For tests: tiny pictures where EVERY byte is the picture's number (0, 1, 2...), so a test can see
// exactly which picture arrived. It can act unplugged after `fail_after` pictures.
#include <stdexcept>
#include <string>

#include "camera_hal/camera.hpp"
#include "pluginlib/class_list_macros.hpp"

namespace camera_hal {

class MockCamera : public Camera {
public:
    void open(const Settings& settings) override {
        if (settings.width <= 0 || settings.height <= 0)
            throw std::runtime_error("mock camera: width and height must be more than 0");
        width_ = settings.width;
        height_ = settings.height;
        fail_after_ = settings.fail_after;
    }

    bool grab(Frame& frame) override {
        if (fail_after_ >= 0 && count_ >= fail_after_) return false;   // "unplugged"
        frame.width = width_;
        frame.height = height_;
        frame.encoding = "bgr8";
        frame.data.assign(static_cast<std::size_t>(width_) * height_ * 3,
                          static_cast<std::uint8_t>(count_ % 256));
        ++count_;
        return true;
    }

    std::string describe() const override {
        return "mock " + std::to_string(width_) + "x" + std::to_string(height_);
    }

private:
    int width_ = 0;
    int height_ = 0;
    int fail_after_ = -1;
    int count_ = 0;
};

}  // namespace camera_hal

PLUGINLIB_EXPORT_CLASS(camera_hal::MockCamera, camera_hal::Camera)
