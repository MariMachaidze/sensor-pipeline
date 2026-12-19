// Reads the LiDAR point cloud and sends a stop/go alert for every scan.
#include <chrono>
#include <cmath>
#include <memory>
#include <vector>

#include "obstacle_stop/obstacle_logic.hpp"
#include "rclcpp/rclcpp.hpp"
#include "robot_msgs/msg/obstacle_alert.hpp"
#include "sensor_msgs/msg/point_cloud2.hpp"
#include "sensor_msgs/point_cloud2_iterator.hpp"
#include "std_msgs/msg/float64.hpp"
#include "visualization_msgs/msg/marker.hpp"

using robot_msgs::msg::ObstacleAlert;
using sensor_msgs::msg::PointCloud2;
using std_msgs::msg::Float64;
using visualization_msgs::msg::Marker;

class Detector : public rclcpp::Node {
public:
    Detector()
        : Node("detector"),
          min_points_(static_cast<std::size_t>(declare_parameter("min_points", 10))),
          decider_(static_cast<float>(declare_parameter("stop_distance", 2.0)),
                   static_cast<float>(declare_parameter("go_distance", 2.3)),
                   static_cast<int>(declare_parameter("scans_needed", 2))) {
        alert_pub_ = create_publisher<ObstacleAlert>("obstacle_alert", 10);
        // Step 14, for the live view: the stop zone as a 3D box, and how long each scan took us.
        zone_pub_ = create_publisher<Marker>("detector/zone", 10);
        time_pub_ = create_publisher<Float64>("detector/processing_ms", 10);
        // Reliable: ask again for lost pieces. A scan is 1.5 MB, sent in many pieces, and with
        // "best effort" one lost piece loses the whole scan (more in step 7).
        rclcpp::QoS qos(5);
        if (!declare_parameter("reliable", true)) qos.best_effort();
        // Fail-safe (step 14): if no scan came for this long, forget the old decision and start from STOP.
        max_gap_ = std::chrono::duration<double>(declare_parameter("max_gap_s", 0.5));
        cloud_sub_ = create_subscription<PointCloud2>(
            "points", qos, [this](const PointCloud2& cloud) { on_cloud(cloud); });
    }

private:
    void on_cloud(const PointCloud2& cloud) {
        const auto start = std::chrono::steady_clock::now();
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

        // Fail-safe: a gap since the last GOOD scan (a blind, empty scan doesn't count) -> start from STOP.
        if (start - last_scan_ > max_gap_) {
            if (last_scan_ != std::chrono::steady_clock::time_point{})
                RCLCPP_WARN(get_logger(), "no good scan for %.1f s: starting again from STOP",
                            std::chrono::duration<double>(start - last_scan_).count());
            decider_.reset();
            last_stop_ = true;
        }
        last_scan_ = start;

        ObstacleAlert alert;
        alert.header = cloud.header;   // keep the time of the MEASUREMENT
        alert.distance = nearest_obstacle(std::move(distances), min_points_);
        alert.stop = decider_.update(alert.distance);
        alert_pub_->publish(alert);

        Float64 took;
        took.data = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        time_pub_->publish(took);
        publish_zone(cloud.header, alert.stop);

        if (alert.stop != last_stop_)
            RCLCPP_INFO(get_logger(), "%s: nearest obstacle %.2f m", alert.stop ? "STOP" : "GO", alert.distance);
        last_stop_ = alert.stop;
    }

    // The stop zone: our path, from the robot's front to stop_distance. A see-through box,
    // red while stopping, green while driving. Drawn in the LiDAR's frame, like the points.
    void publish_zone(const std_msgs::msg::Header& header, bool stop) {
        const double stop_distance = get_parameter("stop_distance").as_double();
        Marker box;
        box.header = header;
        box.ns = "stop_zone";
        box.id = 0;                     // same id every time: replace the old box, don't add one
        box.type = Marker::CUBE;
        box.action = Marker::ADD;
        box.pose.position.x = (path_.min_x + stop_distance) / 2;   // a box is placed by its center
        box.pose.position.z = (path_.min_z + path_.max_z) / 2;
        box.pose.orientation.w = 1.0;   // not turned
        box.scale.x = stop_distance - path_.min_x;
        box.scale.y = 2 * path_.half_width;
        box.scale.z = path_.max_z - path_.min_z;
        box.color.r = stop ? 0.9f : 0.1f;
        box.color.g = stop ? 0.1f : 0.8f;
        box.color.b = 0.1f;
        box.color.a = 0.35f;            // see-through
        zone_pub_->publish(box);
    }

    Path path_;
    std::size_t min_points_;
    StopDecider decider_;
    bool last_stop_ = true;
    std::chrono::duration<double> max_gap_{0.5};
    std::chrono::steady_clock::time_point last_scan_{};   // "never": the first scan resets too
    rclcpp::Publisher<ObstacleAlert>::SharedPtr alert_pub_;
    rclcpp::Publisher<Marker>::SharedPtr zone_pub_;
    rclcpp::Publisher<Float64>::SharedPtr time_pub_;
    rclcpp::Subscription<PointCloud2>::SharedPtr cloud_sub_;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<Detector>());
    rclcpp::shutdown();
}
