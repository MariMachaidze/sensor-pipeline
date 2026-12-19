// A camera that plays a video file (mp4, avi...), like a dashcam recording.
#include <stdexcept>
#include <string>

#include <opencv2/videoio.hpp>

#include "camera_hal/camera.hpp"
#include "pluginlib/class_list_macros.hpp"

namespace camera_hal {

class VideoFileCamera : public Camera {
public:
    void open(const Settings& settings) override {
        path_ = settings.path;
        loop_ = settings.loop;
        if (!video_.open(path_))
            throw std::runtime_error("video file camera: cannot open '" + path_ + "'");
        pictures_ = static_cast<int>(video_.get(cv::CAP_PROP_FRAME_COUNT));
    }

    bool grab(Frame& frame) override {
        cv::Mat picture;
        if (!video_.read(picture)) {                   // the end of the file
            if (!loop_) return false;
            video_.set(cv::CAP_PROP_POS_FRAMES, 0);    // rewind
            if (!video_.read(picture)) return false;
        }
        frame.width = picture.cols;
        frame.height = picture.rows;
        frame.encoding = "bgr8";                       // OpenCV always gives Blue-Green-Red
        frame.data.assign(picture.data, picture.data + picture.total() * picture.elemSize());   // one copy
        return true;
    }

    std::string describe() const override {
        return "video file " + path_ + ", " + std::to_string(pictures_) + " pictures";
    }

private:
    cv::VideoCapture video_;
    std::string path_;
    bool loop_ = true;
    int pictures_ = 0;
};

}  // namespace camera_hal

PLUGINLIB_EXPORT_CLASS(camera_hal::VideoFileCamera, camera_hal::Camera)
