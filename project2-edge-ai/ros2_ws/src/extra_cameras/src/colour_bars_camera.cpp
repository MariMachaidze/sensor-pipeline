// Day 3 step 2: a camera added LATER, in a different package, by "another team".
// The camera node is not changed and not rebuilt, yet it can load this camera by name.
#include <string>

#include "camera_hal/camera.hpp"   // only the interface from camera_hal
#include "pluginlib/class_list_macros.hpp"

namespace extra_cameras {

// The classic TV test picture: 7 coloured stripes. Useful to check colours arrive in the right order.
class ColourBarsCamera : public camera_hal::Camera {
public:
    void open(const camera_hal::Settings& settings) override {
        width_ = settings.width;
        height_ = settings.height;
    }

    bool grab(camera_hal::Frame& frame) override {
        //                         white          yellow       cyan         green        magenta      red          blue
        static const std::uint8_t bars[7][3] = {{255, 255, 255}, {255, 255, 0}, {0, 255, 255}, {0, 255, 0},
                                                {255, 0, 255}, {255, 0, 0}, {0, 0, 255}};   // R, G, B
        frame.width = width_;
        frame.height = height_;
        frame.encoding = "rgb8";
        frame.data.resize(static_cast<std::size_t>(width_) * height_ * 3);
        for (int y = 0; y < height_; ++y)
            for (int x = 0; x < width_; ++x)
                for (int c = 0; c < 3; ++c)
                    frame.data[(static_cast<std::size_t>(y) * width_ + x) * 3 + c] = bars[x * 7 / width_][c];
        return true;
    }

    std::string describe() const override { return "colour bars, from the extra_cameras package"; }

private:
    int width_ = 640;
    int height_ = 480;
};

}  // namespace extra_cameras

PLUGINLIB_EXPORT_CLASS(extra_cameras::ColourBarsCamera, camera_hal::Camera)
