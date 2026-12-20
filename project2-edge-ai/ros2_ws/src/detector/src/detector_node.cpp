// Day 3 steps 4-5: the detector as a ROS 2 node, on the real r2b robot pictures from the step-2 camera.
//
// Step 5: the ROS callback no longer runs the model. It only MOVES the picture into a drop-oldest
// queue (Day 1 step 15) and returns at once. A second thread, the worker, takes the newest picture
// and runs the model. With 1 seat the worker always gets the newest picture: fresh boxes.
// seats = 0 keeps the step 4 way (the model runs inside the callback), for comparison.
//
// For every picture it measures (milliseconds):
//   travel       the camera stamped it -> our callback got it (DDS + ROS's own waiting room)
//   queue        our callback -> the worker took it (our drop-oldest queue; 0 with seats = 0)
//   preprocess, inference, postprocess   the three stages (yolo.cpp)
//   publish      boxes -> ROS message -> sent
// One line per picture goes to a CSV file (timing_csv) for the chart; a summary is printed at the end.
//
// Step 7: each line also records the container's CPU limit at that moment (cpu_limit_cpus), read
// from the kernel, so a chart can show when the limit was cut while the node was running.
#include <chrono>
#include <cstdio>
#include <exception>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include "detector/stats.hpp"
#include "detector/yolo.hpp"
#include "rclcpp/rclcpp.hpp"
#include "robot/drop_oldest_queue.hpp"   // from day1-cpp/include (see CMakeLists.txt)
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

// Step 7: how many CPUs' worth of time this container may use. 0 = no limit.
// docker run --cpus=2 makes the kernel write "200000 100000" here: 200 ms of CPU time
// every 100 ms (across all cores), so 2 CPUs. Without a limit it says "max 100000".
double cpu_limit() {
    std::ifstream file("/sys/fs/cgroup/cpu.max");
    std::string quota;
    double period = 0;
    if (!(file >> quota >> period) || quota == "max" || period <= 0) return 0;
    return std::stod(quota) / period;
}

std::string limit_text(double cpus) {   // "2 CPUs", "0.5 CPUs" or "none"
    if (cpus <= 0) return "none";
    char text[32];
    std::snprintf(text, sizeof text, "%g CPUs", cpus);
    return text;
}

// One picture on its way from the ROS callback to the worker.
struct Frame {
    std::unique_ptr<Image> msg;   // the 6.9 MB message: only this pointer (8 bytes) moves, never the pixels
    Clock::time_point arrived;    // when our callback got it
    double travel_ms;             // camera stamp -> our callback
};
// The compiler checks "never copy": unique_ptr can't be copied, so neither can a Frame.
static_assert(!std::is_copy_constructible_v<Frame>, "a Frame must only ever be moved");

struct Row {   // one picture = one line of the CSV file
    double at_s;   // seconds since the first picture
    double travel, queue, preprocess, inference, postprocess, publish;
    std::size_t found;
    double cpu_limit;   // step 7: the container's CPU limit when this picture was checked (0 = none)
    double total() const { return travel + queue + preprocess + inference + postprocess + publish; }
};

}  // namespace

class DetectorNode : public rclcpp::Node {
public:
    DetectorNode() : Node("detector") {
        const auto model = declare_parameter<std::string>("model", "/models/yolo11n.onnx");
        const int threads = declare_parameter<int>("threads", 0);   // 0 = one per CPU core
        const int seats = declare_parameter<int>("seats", 1);       // 0 = step 4 way, no queue of ours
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
        // Step 7: what the program SEES (cores) is not what it may USE (the limit).
        const double limit = cpu_limit();
        RCLCPP_INFO(get_logger(), "model threads: %d (0 = ONNX Runtime picks one per core it sees) | "
                    "cores seen: %u | CPU limit: %s", threads, std::thread::hardware_concurrency(),
                    limit_text(limit).c_str());

        // 3. Step 5: our queue and the worker thread that empties it.
        if (seats > 0) {
            queue_ = std::make_unique<robot::DropOldestQueue<Frame>>(static_cast<std::size_t>(seats));
            worker_ = std::jthread([this] { work(); });
            RCLCPP_INFO(get_logger(), "drop-oldest queue with %d seat(s); a worker thread runs the model", seats);
        } else {
            RCLCPP_INFO(get_logger(), "no queue of ours: the model runs inside the ROS callback (step 4 way)");
        }

        // 4. Only now start listening. The camera (wait_for_listener) starts when we are ready.
        //    Sensor-data QoS = ROS keeps the last 5 pictures for us (its own waiting room).
        publisher_ = create_publisher<Detections>("detections", 10);
        subscription_ = create_subscription<Image>("camera/image_raw", rclcpp::SensorDataQoS(),
                                                   [this](Image::UniquePtr msg) { on_picture(std::move(msg)); });
    }

    ~DetectorNode() override { stop(); }   // never leave the worker asleep in pop()

    // After Ctrl+C: stop the worker, then the summary table and the CSV file for the chart.
    void finish() {
        stop();
        const std::size_t dropped = queue_ ? queue_->dropped() : 0;
        std::printf("PICTURES reached us %zu | thrown out by our queue %zu | checked %zu | left at the end %zu\n",
                    received_, dropped, rows_.size(), left_);
        if (rows_.empty()) return;
        const double seconds = std::chrono::duration<double>(last_ - first_).count();
        std::printf("RESULT checked %zu pictures in %.1f s = %.1f per second\n", rows_.size(), seconds,
                    seconds > 0 ? static_cast<double>(rows_.size() - 1) / seconds : 0.0);
        std::printf("  %-30s %7s %7s %7s\n", "ms per picture", "median", "p95", "worst");
        const auto line = [this](const char* name, double (*get)(const Row&)) {
            std::vector<double> values;
            for (const Row& r : rows_) values.push_back(get(r));
            std::printf("  %-30s %7.1f %7.1f %7.1f\n", name, detector::percentile(values, 50),
                        detector::percentile(values, 95), detector::percentile(values, 100));
        };
        line("travel (camera -> callback)", [](const Row& r) { return r.travel; });
        line("queue (callback -> worker)", [](const Row& r) { return r.queue; });
        line("preprocess", [](const Row& r) { return r.preprocess; });
        line("inference", [](const Row& r) { return r.inference; });
        line("postprocess", [](const Row& r) { return r.postprocess; });
        line("publish", [](const Row& r) { return r.publish; });
        line("camera -> boxes sent", [](const Row& r) { return r.total(); });

        if (csv_path_.empty()) return;
        std::ofstream csv(csv_path_);
        csv << "picture,at_s,travel_ms,queue_ms,preprocess_ms,inference_ms,postprocess_ms,publish_ms,found,"
               "cpu_limit_cpus\n";
        for (std::size_t i = 0; i < rows_.size(); ++i) {
            const Row& r = rows_[i];
            csv << i + 1 << ',' << r.at_s << ',' << r.travel << ',' << r.queue << ',' << r.preprocess << ','
                << r.inference << ',' << r.postprocess << ',' << r.publish << ',' << r.found << ','
                << r.cpu_limit << '\n';   // 0 = no limit
        }
        std::printf("timing of every picture saved to %s\n", csv_path_.c_str());
    }

private:
    // ROS callback (the executor thread). With a queue it must be quick: hand over and return.
    void on_picture(Image::UniquePtr msg) {
        ++received_;
        // Both processes read the same clock (same computer), so "now - stamp" is fair.
        const double travel = (now() - rclcpp::Time(msg->header.stamp)).seconds() * 1e3;
        if (!queue_) {                     // step 4 way: the model runs right here, ROS's room fills up
            process(*msg, travel, 0.0);
            return;
        }
        queue_->push(Frame{std::move(msg), Clock::now(), travel});   // a full seat throws out the OLDEST
    }

    // Worker thread: take the newest picture, run the model, repeat. Ends when the queue is closed.
    void work() {
        while (auto frame = queue_->pop()) {
            if (!rclcpp::ok()) {           // Ctrl+C: don't start new pictures, just count what's left
                ++left_;
                continue;
            }
            process(*frame->msg, frame->travel_ms, ms_since(frame->arrived));
        }
    }

    void stop() {
        if (queue_) queue_->close();       // wakes the worker; it finishes its picture and drains the rest
        if (worker_.joinable()) worker_.join();
    }

    // Runs in ONE thread only: the worker (seats > 0) or the executor (seats = 0). So rows_ needs no lock.
    void process(const Image& msg, double travel, double queued) {
        if ((msg.encoding != "rgb8" && msg.encoding != "bgr8") ||
            msg.data.size() < static_cast<std::size_t>(msg.step) * msg.height) {
            RCLCPP_WARN_ONCE(get_logger(), "skipping '%s' pictures: only whole rgb8 and bgr8 are supported",
                             msg.encoding.c_str());
            return;
        }
        const auto started = Clock::now();
        if (rows_.empty()) first_ = last_report_ = started;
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
        const double publish_ms = ms_since(start);
        rows_.push_back({std::chrono::duration<double>(started - first_).count(), travel, queued, t.preprocess,
                         t.inference, t.postprocess, publish_ms, found.size(), cpu_limit()});

        last_ = Clock::now();
        latest_.clear();
        for (const auto& d : found) latest_ += d.name + " " + std::to_string(d.score).substr(0, 4) + ", ";
        if (rows_.size() == 30 && !save_to_.empty()) save(picture, msg.encoding == "rgb8", found);
        if (last_ - last_report_ >= 1s) report();
    }

    void report() {   // once a second, from the same thread as process()
        const std::size_t n = rows_.size() - reported_;
        double travel = 0, queue = 0, inference = 0;
        for (std::size_t i = reported_; i < rows_.size(); ++i) {
            travel += rows_[i].travel;
            queue += rows_[i].queue;
            inference += rows_[i].inference;
        }
        RCLCPP_INFO(get_logger(), "last second: %zu pictures checked | average travel %.0f ms, queue %.0f ms, "
                    "inference %.0f ms | CPU limit %s | latest: %s", n, travel / n, queue / n, inference / n,
                    limit_text(rows_.back().cpu_limit).c_str(),
                    latest_.empty() ? "nothing" : latest_.c_str());
        reported_ = rows_.size();
        last_report_ = last_;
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
    std::string csv_path_, save_to_, latest_;
    std::vector<Row> rows_;
    std::size_t reported_ = 0, received_ = 0, left_ = 0;
    Clock::time_point first_, last_, last_report_;
    std::unique_ptr<robot::DropOldestQueue<Frame>> queue_;   // null when seats = 0
    std::jthread worker_;                                     // last: started after everything it uses exists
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
