// Day 2 step 10: receives the messages, measures how long each one took, prints a summary,
// saves every single delay to a CSV file, then stops the program.
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "latency_lab/stats.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_components/register_node_macro.hpp"
#include "robot_msgs/msg/ping.hpp"

namespace latency_lab {

using robot_msgs::msg::Ping;
using namespace std::chrono_literals;

class Sink : public rclcpp::Node {
public:
    explicit Sink(const rclcpp::NodeOptions& options) : Node("sink", options) {
        count_ = static_cast<std::size_t>(declare_parameter("count", 100));
        mode_ = declare_parameter("mode", std::string("?"));   // only a label for the printout
        csv_ = declare_parameter("csv", std::string(""));      // where to save every delay ("" = don't)
        delays_us_.reserve(count_);
        numbers_.reserve(count_);

        // Same rules as the source. The callback takes a unique_ptr: "this message is now mine".
        sub_ = create_subscription<Ping>("ping", rclcpp::QoS(10).reliable(),
                                         [this](Ping::UniquePtr msg) { on_ping(std::move(msg)); });

        // Give up if nothing arrives for 30 s, or if messages stop for 5 s (lost, or the sender died).
        started_ = last_ = now();
        check_ = create_wall_timer(1s, [this] {
            const auto silent = now() - (delays_us_.empty() ? started_ : last_);
            if (silent > rclcpp::Duration(delays_us_.empty() ? 30s : 5s)) finish();
        });
    }

private:
    void on_ping(Ping::UniquePtr msg) {
        last_ = now();                                           // stopwatch stops here
        delays_us_.push_back((last_ - rclcpp::Time(msg->sent)).nanoseconds() / 1000.0);
        numbers_.push_back(msg->number);                         // to see later which ones were lost
        size_ = msg->payload.size();
        if (delays_us_.size() == count_) finish();
    }

    void finish() {
        if (done_) return;    // only once, even if the 1 s check fires again before the program stops
        done_ = true;
        const Summary s = summarize(delays_us_);
        std::printf("RESULT %-9s %8zu bytes  got %3zu/%zu  average %8.1f us  median %8.1f us  worst %8.1f us\n",
                    mode_.c_str(), size_, s.count, count_, s.average, s.median, s.worst);
        std::fflush(stdout);
        if (!csv_.empty()) {
            std::ofstream out(csv_);
            out << "number,delay_us\n";
            for (std::size_t i = 0; i < delays_us_.size(); ++i) out << numbers_[i] << ',' << delays_us_[i] << '\n';
        }
        rclcpp::shutdown();   // the test is over: stop the whole program (also the container)
    }

    rclcpp::Subscription<Ping>::SharedPtr sub_;
    rclcpp::TimerBase::SharedPtr check_;
    std::vector<double> delays_us_;
    std::vector<uint32_t> numbers_;
    std::size_t count_ = 0, size_ = 0;
    bool done_ = false;
    std::string mode_, csv_;
    rclcpp::Time started_, last_;
};

}  // namespace latency_lab

RCLCPP_COMPONENTS_REGISTER_NODE(latency_lab::Sink)
