// Day 3 step 2: ONE camera node for every camera. The "camera_type" parameter picks the plugin.
// This program never mentions SimCamera, VideoFileCamera... and does not link their code:
// pluginlib finds and loads the right library (.so file) when the node starts.
#include <chrono>
#include <cstdio>
#include <exception>
#include <memory>
#include <string>

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include "camera_hal/camera.hpp"
#include "pluginlib/class_loader.hpp"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/image.hpp"

using Image = sensor_msgs::msg::Image;

class CameraNode : public rclcpp::Node {
public:
    explicit CameraNode(const rclcpp::NodeOptions& options = rclcpp::NodeOptions())
        : Node("camera", options), loader_("camera_hal", "camera_hal::Camera") {
        const auto type = declare_parameter<std::string>("camera_type", "camera_hal::SimCamera");
        camera_hal::Settings settings;
        settings.path = declare_parameter<std::string>("path", "");
        settings.topic = declare_parameter<std::string>("topic", "");
        settings.width = declare_parameter<int>("width", 640);
        settings.height = declare_parameter<int>("height", 480);
        settings.loop = declare_parameter<bool>("loop", true);
        const double rate_hz = declare_parameter<double>("rate_hz", 30.0);
        save_to_ = declare_parameter<std::string>("save_picture", "");   // for us: save picture #10 as a JPEG
        // Step 3: start only when someone listens, so pictures sent before the two sides found
        // each other (discovery) don't count as "lost on the way".
        wait_for_listener_ = declare_parameter<bool>("wait_for_listener", false);

        try {
            camera_ = loader_.createUniqueInstance(type);   // look up the name, load its .so, make one
        } catch (const pluginlib::PluginlibException& e) {
            std::string known;
            for (const auto& name : loader_.getDeclaredClasses()) known += "\n  " + name;
            RCLCPP_FATAL(get_logger(), "no camera called '%s'. Installed cameras:%s", type.c_str(), known.c_str());
            throw;
        }
        camera_->open(settings);   // throws with a clear message if this camera can't start
        RCLCPP_INFO(get_logger(), "%s -> %s", type.c_str(), camera_->describe().c_str());

        // Sensor-data QoS (Day 2 step 7): best effort, keep the last 5. An old picture is useless.
        publisher_ = create_publisher<Image>("camera/image_raw", rclcpp::SensorDataQoS());
        timer_ = create_wall_timer(std::chrono::duration<double>(1.0 / rate_hz), [this] { send_picture(); });
        report_ = create_wall_timer(std::chrono::seconds(1), [this] { report(); });
    }

    int total_sent() const { return total_; }

private:
    void send_picture() {
        if (wait_for_listener_ && publisher_->get_subscription_count() == 0) return;
        camera_hal::Frame frame;
        if (!camera_->grab(frame)) {
            ++missed_;
            return;
        }
        auto msg = std::make_unique<Image>();
        msg->header.stamp = now();
        msg->header.frame_id = "camera";
        msg->width = static_cast<std::uint32_t>(frame.width);
        msg->height = static_cast<std::uint32_t>(frame.height);
        msg->encoding = frame.encoding;
        msg->step = msg->width * 3;
        msg->data = std::move(frame.data);   // move the bytes into the message, don't copy them
        if (++total_ == 10 && !save_to_.empty()) save(*msg);
        last_size_ = std::to_string(msg->width) + "x" + std::to_string(msg->height) + " " + msg->encoding;
        ++sent_;
        publisher_->publish(std::move(msg));
    }

    void report() {
        RCLCPP_INFO(get_logger(), "last second: %d pictures sent (%s), %d without a picture",
                    sent_, last_size_.c_str(), missed_);
        sent_ = missed_ = 0;
    }

    void save(const Image& msg) const {
        cv::Mat picture(static_cast<int>(msg.height), static_cast<int>(msg.width), CV_8UC3,
                        const_cast<std::uint8_t*>(msg.data.data()));   // a view of the bytes, no copy
        cv::Mat bgr;
        if (msg.encoding == "rgb8") cv::cvtColor(picture, bgr, cv::COLOR_RGB2BGR);
        else bgr = picture;
        cv::imwrite(save_to_, bgr);
        RCLCPP_INFO(get_logger(), "saved picture #10 to %s", save_to_.c_str());
    }

    // ORDER MATTERS: members are destroyed bottom to top. camera_ must go BEFORE loader_,
    // because loader_ unloads the .so file that holds the camera's code.
    pluginlib::ClassLoader<camera_hal::Camera> loader_;
    pluginlib::UniquePtr<camera_hal::Camera> camera_;
    rclcpp::Publisher<Image>::SharedPtr publisher_;
    rclcpp::TimerBase::SharedPtr timer_;
    rclcpp::TimerBase::SharedPtr report_;
    std::string save_to_;
    std::string last_size_ = "none yet";
    bool wait_for_listener_ = false;
    int total_ = 0;
    int sent_ = 0;
    int missed_ = 0;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    try {
        auto node = std::make_shared<CameraNode>();
        rclcpp::spin(node);                                   // until Ctrl+C
        std::printf("SENT %d pictures in total\n", node->total_sent());
    } catch (const std::exception& e) {
        RCLCPP_FATAL(rclcpp::get_logger("camera"), "%s", e.what());
        rclcpp::shutdown();
        return 1;
    }
    rclcpp::shutdown();
    return 0;
}
