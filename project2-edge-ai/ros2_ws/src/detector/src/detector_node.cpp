// Day 3 step 4: the detector as a ROS 2 node, on the real r2b robot pictures from the step-2 camera.
// For every picture it measures 5 times (milliseconds):
//   waited       the camera stamped it -> we started on it (travel + time in the waiting room)
//   preprocess, inference, postprocess   the three stages (yolo.cpp)
//   publish      boxes -> ROS message -> sent
// One line per picture goes to a CSV file (timing_csv) for the chart; a summary is printed at the end.
#include <chrono>
#include <cstdio>
#include <exception>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include "detector/stats.hpp"
#include "detector/yolo.hpp"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/image.hpp"
#include "vision_msgs/msg/detection2_d_array.hpp"

using Image = sensor_msgs::msg::Image;
using Detections = vision_msgs::msg::Detection2DArray;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

namespace {

double ms_since(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

struct Row {   // one picture = one line of the CSV file
    double at_s;   // seconds since the first picture
    double waited, preprocess, inference, postprocess, publish;
    std::size_t found;
    double total() const { return waited + preprocess + inference + postprocess + publish; }
};

}  // namespace

class DetectorNode : public rclcpp::Node {
public:
    DetectorNode() : Node("detector") {
        const auto model = declare_parameter<std::string>("model", "/models/yolo11n.onnx");
        const int threads = declare_parameter<int>("threads", 0);   // 0 = one per CPU core
        csv_path_ = declare_parameter<std::string>("timing_csv", "");
        save_to_ = declare_parameter<std::string>("save_picture", "");   // picture #30 with its boxes

        // 1. Load the model ONCE, before any picture arrives.
        const auto start = Clock::now();
        yolo_ = std::make_unique<detector::YoloDetector>(model, threads);
        const double load_ms = ms_since(start);

        // 2. Warm-up: the first run is slower (ONNX Runtime sets up memory and threads).
        //    Pay for it now, on a grey picture, not on the first robot picture.
        const cv::Mat grey(1200, 1920, CV_8UC3, cv::Scalar::all(114));
        detector::StageTimes first, second;
        yolo_->detect(grey, true, first);
        yolo_->detect(grey, true, second);
        RCLCPP_INFO(get_logger(), "model loaded in %.0f ms | warm-up: first run %.0f ms, second run %.0f ms",
                    load_ms, first.inference, second.inference);

        // 3. Only now start listening. The camera (wait_for_listener) starts when we are ready.
        //    Sensor-data QoS = keep the last 5 pictures: the waiting room has 5 seats.
        publisher_ = create_publisher<Detections>("detections", 10);
        subscription_ = create_subscription<Image>("camera/image_raw", rclcpp::SensorDataQoS(),
                                                   [this](Image::UniquePtr msg) { on_picture(*msg); });
        report_ = create_wall_timer(1s, [this] { report(); });
    }

    // After Ctrl+C: the summary table, and the CSV file for the chart.
    void finish() const {
        if (rows_.empty()) {
            std::printf("RESULT checked 0 pictures\n");
            return;
        }
        const double seconds = std::chrono::duration<double>(last_ - first_).count();
        std::printf("RESULT checked %zu pictures in %.1f s = %.1f per second\n", rows_.size(), seconds,
                    seconds > 0 ? static_cast<double>(rows_.size() - 1) / seconds : 0.0);
        std::printf("  %-26s %7s %7s %7s\n", "ms per picture", "median", "p95", "worst");
        const auto line = [this](const char* name, double (*get)(const Row&)) {
            std::vector<double> values;
            for (const Row& r : rows_) values.push_back(get(r));
            std::printf("  %-26s %7.1f %7.1f %7.1f\n", name, detector::percentile(values, 50),
                        detector::percentile(values, 95), detector::percentile(values, 100));
        };
        line("waited (travel + queue)", [](const Row& r) { return r.waited; });
        line("preprocess", [](const Row& r) { return r.preprocess; });
        line("inference", [](const Row& r) { return r.inference; });
        line("postprocess", [](const Row& r) { return r.postprocess; });
        line("publish", [](const Row& r) { return r.publish; });
        line("camera -> boxes sent", [](const Row& r) { return r.total(); });

        if (csv_path_.empty()) return;
        std::ofstream csv(csv_path_);
        csv << "picture,at_s,waited_ms,preprocess_ms,inference_ms,postprocess_ms,publish_ms,found\n";
        for (std::size_t i = 0; i < rows_.size(); ++i) {
            const Row& r = rows_[i];
            csv << i + 1 << ',' << r.at_s << ',' << r.waited << ',' << r.preprocess << ',' << r.inference << ','
                << r.postprocess << ',' << r.publish << ',' << r.found << '\n';
        }
        std::printf("timing of every picture saved to %s\n", csv_path_.c_str());
    }

private:
    void on_picture(const Image& msg) {
        // Both processes read the same clock (same computer), so "now - stamp" is fair.
        const double waited = (now() - rclcpp::Time(msg.header.stamp)).seconds() * 1e3;
        if ((msg.encoding != "rgb8" && msg.encoding != "bgr8") ||
            msg.data.size() < static_cast<std::size_t>(msg.step) * msg.height) {
            RCLCPP_WARN_ONCE(get_logger(), "skipping '%s' pictures: only whole rgb8 and bgr8 are supported",
                             msg.encoding.c_str());
            return;
        }
        const auto started = Clock::now();
        if (rows_.empty()) first_ = started;
        // A view of the message's bytes: no copy of the 6.9 MB (step 2's save() did the same).
        const cv::Mat picture(static_cast<int>(msg.height), static_cast<int>(msg.width), CV_8UC3,
                              const_cast<std::uint8_t*>(msg.data.data()), msg.step);
        detector::StageTimes t;
        const auto found = yolo_->detect(picture, msg.encoding == "rgb8", t);

        const auto start = Clock::now();
        auto out = std::make_unique<Detections>();
        out->header = msg.header;   // the PICTURE's time stamp, so anyone can match these boxes to their picture
        for (const auto& d : found) {
            vision_msgs::msg::Detection2D box;
            box.header = msg.header;
            box.bbox.center.position.x = (d.x1 + d.x2) / 2;   // the standard message wants centre + size
            box.bbox.center.position.y = (d.y1 + d.y2) / 2;
            box.bbox.size_x = d.x2 - d.x1;
            box.bbox.size_y = d.y2 - d.y1;
            vision_msgs::msg::ObjectHypothesisWithPose guess;
            guess.hypothesis.class_id = d.name;
            guess.hypothesis.score = d.score;
            box.results.push_back(guess);
            out->detections.push_back(std::move(box));
        }
        publisher_->publish(std::move(out));
        rows_.push_back({std::chrono::duration<double>(started - first_).count(), waited, t.preprocess,
                         t.inference, t.postprocess, ms_since(start), found.size()});

        last_ = Clock::now();
        latest_.clear();
        for (const auto& d : found) latest_ += d.name + " " + std::to_string(d.score).substr(0, 4) + ", ";
        if (rows_.size() == 30 && !save_to_.empty()) save(picture, msg.encoding == "rgb8", found);
    }

    void report() {
        const std::size_t n = rows_.size() - reported_;
        if (n == 0) return;
        double waited = 0, inference = 0;
        for (std::size_t i = reported_; i < rows_.size(); ++i) {
            waited += rows_[i].waited;
            inference += rows_[i].inference;
        }
        RCLCPP_INFO(get_logger(), "last second: %zu pictures checked | average waited %.0f ms, inference %.0f ms | "
                    "latest: %s", n, waited / n, inference / n, latest_.empty() ? "nothing" : latest_.c_str());
        reported_ = rows_.size();
    }

    void save(const cv::Mat& picture, bool is_rgb, const std::vector<detector::Detection>& found) const {
        cv::Mat bgr;   // a new picture: drawing must not change the message's bytes
        if (is_rgb) cv::cvtColor(picture, bgr, cv::COLOR_RGB2BGR);
        else bgr = picture.clone();
        for (const auto& d : found) {
            cv::rectangle(bgr, {int(d.x1), int(d.y1)}, {int(d.x2), int(d.y2)}, {0, 200, 0}, 3);
            cv::putText(bgr, d.name + " " + std::to_string(d.score).substr(0, 4), {int(d.x1) + 4, std::max(int(d.y1) - 10, 30)},
                        cv::FONT_HERSHEY_SIMPLEX, 1.2, {0, 200, 0}, 3);
        }
        cv::imwrite(save_to_, bgr);
        RCLCPP_INFO(get_logger(), "saved picture #30 with its boxes to %s", save_to_.c_str());
    }

    std::unique_ptr<detector::YoloDetector> yolo_;
    rclcpp::Publisher<Detections>::SharedPtr publisher_;
    rclcpp::Subscription<Image>::SharedPtr subscription_;
    rclcpp::TimerBase::SharedPtr report_;
    std::string csv_path_, save_to_, latest_;
    std::vector<Row> rows_;
    std::size_t reported_ = 0;
    Clock::time_point first_, last_;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    try {
        auto node = std::make_shared<DetectorNode>();
        rclcpp::spin(node);   // until Ctrl+C
        node->finish();
    } catch (const std::exception& e) {   // Ort::Exception is a std::exception too
        RCLCPP_FATAL(rclcpp::get_logger("detector"), "%s", e.what());
        rclcpp::shutdown();
        return 1;
    }
    rclcpp::shutdown();
    return 0;
}
