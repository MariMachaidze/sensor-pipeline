// Reads the LiDAR point cloud and sends a stop/go alert for every scan.
#include <cmath>
#include <memory>
#include <vector>

#include "obstacle_stop/obstacle_logic.hpp"
#include "rclcpp/rclcpp.hpp"
#include "robot_msgs/msg/obstacle_alert.hpp"
#include "sensor_msgs/msg/point_cloud2.hpp"
#include "sensor_msgs/point_cloud2_iterator.hpp"

using robot_msgs::msg::ObstacleAlert;
using sensor_msgs::msg::PointCloud2;

class Detector : public rclcpp::Node {
public:
    Detector()
        : Node("detector"),
          min_points_(static_cast<std::size_t>(declare_parameter("min_points", 10))),
          decider_(static_cast<float>(declare_parameter("stop_distance", 2.0)),
                   static_cast<float>(declare_parameter("go_distance", 2.3)),
                   static_cast<int>(declare_parameter("scans_needed", 2))) {
        alert_pub_ = create_publisher<ObstacleAlert>("obstacle_alert", 10);
        // Reliable: ask again for lost pieces. A scan is 1.5 MB, sent in many pieces, and with
        // "best effort" one lost piece loses the whole scan (more in step 7).
        rclcpp::QoS qos(5);
        if (!declare_parameter("reliable", true)) qos.best_effort();
        cloud_sub_ = create_subscription<PointCloud2>(
            "points", qos, [this](const PointCloud2& cloud) { on_cloud(cloud); });
    }

private:
    void on_cloud(const PointCloud2& cloud) {
        std::vector<float> distances;   // of the points in our path
        std::size_t valid_points = 0;

        // Walk through x, y and z of every point.
        sensor_msgs::PointCloud2ConstIterator<float> x(cloud, "x"), y(cloud, "y"), z(cloud, "z");
        for (; x != x.end(); ++x, ++y, ++z) {
            if (!std::isfinite(*x) || !std::isfinite(*y) || !std::isfinite(*z)) continue;
            ++valid_points;
            if (in_path(path_, *x, *y, *z)) distances.push_back(*x);
        }

        // An empty scan means a blind sensor, NOT a free path. Stay silent: the motor then stops itself.
        if (valid_points == 0) {
            RCLCPP_ERROR(get_logger(), "the scan has no points: is the LiDAR broken?");
            return;
        }

        ObstacleAlert alert;
        alert.header = cloud.header;   // keep the time of the MEASUREMENT
        alert.distance = nearest_obstacle(std::move(distances), min_points_);
        alert.stop = decider_.update(alert.distance);
        alert_pub_->publish(alert);

        if (alert.stop != last_stop_)
            RCLCPP_INFO(get_logger(), "%s: nearest obstacle %.2f m", alert.stop ? "STOP" : "GO", alert.distance);
        last_stop_ = alert.stop;
    }

    Path path_;
    std::size_t min_points_;
    StopDecider decider_;
    bool last_stop_ = true;
    rclcpp::Publisher<ObstacleAlert>::SharedPtr alert_pub_;
    rclcpp::Subscription<PointCloud2>::SharedPtr cloud_sub_;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<Detector>());
    rclcpp::shutdown();
}
