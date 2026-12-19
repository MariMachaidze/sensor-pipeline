// Day 3 step 3: the receiving side. Counts the pictures that arrive whole, and how old they are.
// Age = arrival time - header.stamp (the moment the camera node sent it). Both containers run on
// the same computer, so they read the same clock, and the subtraction is fair.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <numeric>
#include <vector>

#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/image.hpp"

using Image = sensor_msgs::msg::Image;
using namespace std::chrono_literals;

class PictureCounter : public rclcpp::Node {
public:
    PictureCounter() : Node("picture_counter") {
        // The same QoS as the camera: best effort, keep the last 5. A lost piece = a lost picture.
        sub_ = create_subscription<Image>("camera/image_raw", rclcpp::SensorDataQoS(),
                                          [this](Image::UniquePtr msg) { on_picture(*msg); });
        report_ = create_wall_timer(1s, [this] {
            if (this_second_ > 0) RCLCPP_INFO(get_logger(), "last second: %d pictures arrived", this_second_);
            this_second_ = 0;
        });
    }

    void print_result() const {
        if (ages_ms_.empty()) {
            std::printf("RESULT received 0 pictures\n");
            return;
        }
        std::vector<double> sorted = ages_ms_;
        std::sort(sorted.begin(), sorted.end());
        const double average = std::accumulate(sorted.begin(), sorted.end(), 0.0) / sorted.size();
        std::printf("RESULT received %zu pictures (%d broken) | age average %.1f ms, p50 %.1f ms, worst %.1f ms\n",
                    sorted.size(), broken_, average, sorted[sorted.size() / 2], sorted.back());
    }

private:
    void on_picture(const Image& msg) {
        ages_ms_.push_back((now() - rclcpp::Time(msg.header.stamp)).seconds() * 1e3);
        if (msg.data.size() != static_cast<std::size_t>(msg.step) * msg.height) ++broken_;
        ++this_second_;
    }

    rclcpp::Subscription<Image>::SharedPtr sub_;
    rclcpp::TimerBase::SharedPtr report_;
    std::vector<double> ages_ms_;
    int this_second_ = 0;
    int broken_ = 0;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    auto node = std::make_shared<PictureCounter>();
    rclcpp::spin(node);   // until Ctrl+C
    node->print_result();
    rclcpp::shutdown();
}
