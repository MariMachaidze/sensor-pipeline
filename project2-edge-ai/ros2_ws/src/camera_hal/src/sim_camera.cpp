// A made-up camera: a blue-to-turquoise gradient with a white square that moves 8 pixels per picture.
// Needs no hardware and no files, so it works anywhere (laptop, CI).
#include <algorithm>
#include <stdexcept>
#include <string>

#include "camera_hal/camera.hpp"
#include "pluginlib/class_list_macros.hpp"

namespace camera_hal {

class SimCamera : public Camera {
public:
    void open(const Settings& settings) override {
        if (settings.width <= 0 || settings.height <= 0)
            throw std::runtime_error("simulated camera: width and height must be more than 0");
        width_ = settings.width;
        height_ = settings.height;
    }

    bool grab(Frame& frame) override {
        frame.width = width_;
        frame.height = height_;
        frame.encoding = "bgr8";
        frame.data.resize(static_cast<std::size_t>(width_) * height_ * 3);

        const int side = std::max(1, height_ / 4);                    // the square's size
        const int left = (count_ * 8) % std::max(1, width_ - side);   // moves right, then starts over
        const int top = (height_ - side) / 2;
        for (int y = 0; y < height_; ++y) {
            for (int x = 0; x < width_; ++x) {
                std::uint8_t* pixel = &frame.data[(static_cast<std::size_t>(y) * width_ + x) * 3];
                const bool in_square = x >= left && x < left + side && y >= top && y < top + side;
                const auto shade = static_cast<std::uint8_t>(255 * x / width_);
                pixel[0] = in_square ? 255 : 200;     // blue
                pixel[1] = in_square ? 255 : shade;   // green
                pixel[2] = in_square ? 255 : 60;      // red
            }
        }
        ++count_;
        return true;
    }

    std::string describe() const override {
        return "simulated " + std::to_string(width_) + "x" + std::to_string(height_) + ", a moving square";
    }

private:
    int width_ = 0;
    int height_ = 0;
    int count_ = 0;
};

}  // namespace camera_hal

// Puts SimCamera on pluginlib's list, as a kind of camera_hal::Camera.
PLUGINLIB_EXPORT_CLASS(camera_hal::SimCamera, camera_hal::Camera)
