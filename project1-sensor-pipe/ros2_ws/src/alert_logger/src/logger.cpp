// Saves every obstacle alert to a CSV file.
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <memory>
#include <string>
#include <thread>

#include "alert_logger/row_writer.hpp"
#include "rclcpp/rclcpp.hpp"
#include "robot_msgs/msg/obstacle_alert.hpp"

using robot_msgs::msg::ObstacleAlert;

class Logger : public rclcpp::Node {
public:
    Logger()
        : Node("logger"),
          use_thread_(declare_parameter("use_thread", true)),
          slow_disk_(declare_parameter("slow_disk_ms", 0)),
          writer_(declare_parameter("file", std::string("alerts.csv")), 1000,   // 1000 rows = 100 s of alerts
                  use_thread_ ? slow_disk_ : std::chrono::milliseconds(0)) {
        sub_ = create_subscription<ObstacleAlert>(
            "obstacle_alert", 10,
            [this](const ObstacleAlert& alert, const rclcpp::MessageInfo& info) { on_alert(alert, info); });
        RCLCPP_INFO(get_logger(), "ready, slow disk: %d ms, own thread: %s",
                    static_cast<int>(slow_disk_.count()), use_thread_ ? "yes" : "no");
    }

    void finish() {
        std::printf("stopping, saving what is still in the queue...\n");
        std::fflush(stdout);
        const std::size_t saved = writer_.finish();
        std::printf("received %zu, saved %zu, never reached us %zu\n", received_, saved, missed_);
    }

private:
    void on_alert(const ObstacleAlert& alert, const rclcpp::MessageInfo& info) {
        count_missed(info.get_rmw_message_info().publication_sequence_number);
        ++received_;
        // The experiment: without its own thread, the slow disk makes THIS callback slow.
        if (!use_thread_) std::this_thread::sleep_for(slow_disk_);
        writer_.add({rclcpp::Time(alert.header.stamp).seconds(), alert.stop, alert.distance});
    }

    // ROS numbers the messages of a publisher 1, 2, 3... If we see 5 and then 8, we missed 2.
    void count_missed(std::uint64_t number) {
        if (last_number_ != 0 && number > last_number_ + 1) missed_ += number - last_number_ - 1;
        last_number_ = number;
    }

    bool use_thread_;
    std::chrono::milliseconds slow_disk_;
    RowWriter writer_;
    std::size_t received_ = 0;
    std::size_t missed_ = 0;
    std::uint64_t last_number_ = 0;
    rclcpp::Subscription<ObstacleAlert>::SharedPtr sub_;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    try {
        auto node = std::make_shared<Logger>();
        rclcpp::spin(node);   // until Ctrl+C
        node->finish();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "logger: %s\n", e.what());
        return 1;
    }
    rclcpp::shutdown();
}
