#pragma once
// Day 3 step 2: the camera HAL (hardware abstraction layer).
// The rest of the robot talks to "a Camera" and never knows which one is behind it: a simulated
// one, a video file, a robot recording, a mock for tests, or (on a real robot) a USB camera.
// Same idea as the Day 1 Sensor interface, but the list of cameras is NOT written in our code:
// pluginlib finds them at run time (see plugins.xml).
#include <cstdint>
#include <string>
#include <vector>

namespace camera_hal {

// One picture: width x height pixels, 3 bytes per pixel, row after row.
struct Frame {
    int width = 0;
    int height = 0;
    std::string encoding;            // colour order: "bgr8" or "rgb8" (the sensor_msgs/Image names)
    std::vector<std::uint8_t> data;  // width * height * 3 bytes
};

// Every setting any camera may need. Each camera reads only the ones it uses.
struct Settings {
    std::string path;      // video file, or recording folder
    std::string topic;     // recording: which camera inside it
    int width = 640;       // simulated and mock cameras: picture size
    int height = 480;
    int fail_after = -1;   // mock: act unplugged after this many pictures (-1 = never)
    bool loop = true;      // video and recording: start again at the end
};

// The interface: what EVERY camera can do. It says nothing about how.
class Camera {
public:
    virtual ~Camera() = default;   // virtual: deleting through a Camera* cleans up the real camera

    // pluginlib creates cameras with an EMPTY constructor, so the settings arrive here.
    // Throws std::runtime_error if the camera can't start (file missing, topic not found...).
    virtual void open(const Settings& settings) = 0;

    // Fill `frame` with the next picture. false = no picture (unplugged, or the end of a file).
    // Same idea as OpenCV's  bool VideoCapture::read(Mat&).
    virtual bool grab(Frame& frame) = 0;

    // One line for the log, e.g. "recording .../hawk_0_left_rgb_image, 150 pictures".
    virtual std::string describe() const = 0;
};

}  // namespace camera_hal
