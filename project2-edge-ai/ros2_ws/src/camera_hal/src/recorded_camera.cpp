// A camera that replays one camera topic from a robot recording (an r2b bag), picture by picture.
// Unlike "ros2 bag play" it needs no second program: the pictures come straight out of the file.
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "camera_hal/camera.hpp"
#include "pluginlib/class_list_macros.hpp"
#include "rosbag2_compression/sequential_compression_reader.hpp"
#include "rosbag2_cpp/reader.hpp"
#include "rosbag2_storage/metadata_io.hpp"
#include "sensor_msgs/msg/image.hpp"

namespace camera_hal {

class RecordedCamera : public Camera {
public:
    void open(const Settings& settings) override {
        path_ = settings.path;
        topic_ = settings.topic;
        loop_ = settings.loop;
        if (topic_.empty())
            throw std::runtime_error("recorded camera: set 'topic' (which camera in the recording)");
        start();
        for (const auto& t : reader_->get_metadata().topics_with_message_count)
            if (t.topic_metadata.name == topic_) pictures_ = static_cast<int>(t.message_count);
        if (pictures_ == 0)
            throw std::runtime_error("recorded camera: no topic '" + topic_ + "' in " + path_);
    }

    bool grab(Frame& frame) override {
        if (!reader_->has_next()) {                    // the end of the recording
            if (!loop_) return false;
            start();                                   // open it again from the start
            if (!reader_->has_next()) return false;
        }
        auto image = reader_->read_next<sensor_msgs::msg::Image>();   // bytes from the file -> an Image
        const std::size_t row = static_cast<std::size_t>(image.width) * 3;
        if (image.step != row)
            throw std::runtime_error("recorded camera: rows with padding are not supported");
        frame.width = static_cast<int>(image.width);
        frame.height = static_cast<int>(image.height);
        frame.encoding = image.encoding;               // r2b HAWK: "rgb8"
        frame.data = std::move(image.data);            // move, not copy: 6.9 MB per picture
        return true;
    }

    std::string describe() const override {
        return "recording " + path_ + " / " + topic_ + ", " + std::to_string(pictures_) + " pictures";
    }

private:
    void start() {
        // The r2b recording squeezes every message with zstd (metadata.yaml: compression_mode MESSAGE):
        // a 6.9 MB picture is stored as ~2.8 MB. The plain reader would hand us the squeezed bytes,
        // so pick the reader that unpacks them when the recording says it is compressed.
        rosbag2_storage::MetadataIo metadata;
        const bool compressed = metadata.metadata_file_exists(path_) &&
                                !metadata.read_metadata(path_).compression_format.empty();
        if (compressed)
            reader_ = std::make_unique<rosbag2_cpp::Reader>(
                std::make_unique<rosbag2_compression::SequentialCompressionReader>());
        else
            reader_ = std::make_unique<rosbag2_cpp::Reader>();
        reader_->open(path_);                          // throws if it isn't a recording
        rosbag2_storage::StorageFilter only_this_camera;
        only_this_camera.topics = {topic_};
        reader_->set_filter(only_this_camera);         // skip the LiDAR, IMU and other cameras
    }

    std::unique_ptr<rosbag2_cpp::Reader> reader_;
    std::string path_;
    std::string topic_;
    bool loop_ = true;
    int pictures_ = 0;
};

}  // namespace camera_hal

PLUGINLIB_EXPORT_CLASS(camera_hal::RecordedCamera, camera_hal::Camera)
