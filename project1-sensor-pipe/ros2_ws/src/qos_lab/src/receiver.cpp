// Counts which numbered messages arrive, and how late. Prints one RESULT line, then quits:
// `quiet_s` seconds after the last message, or after `timeout_s` if nothing arrives at all.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <vector>

#include "rclcpp/rclcpp.hpp"
#include "robot_msgs/msg/ping.hpp"

using namespace std::chrono_literals;
using robot_msgs::msg::Ping;
using Clock = std::chrono::steady_clock;

class Receiver : public rclcpp::Node {
public:
    Receiver() : Node("receiver") {
        reliable_ = declare_parameter("reliable", true);
        count_ = declare_parameter("count", 100);
        timeout_ = std::chrono::duration<double>(declare_parameter("timeout_s", 20.0));
        quiet_ = std::chrono::duration<double>(declare_parameter("quiet_s", 3.0));
        seen_.assign(static_cast<std::size_t>(count_) + 1, false);

        rclcpp::QoS qos(static_cast<std::size_t>(declare_parameter("depth", 10)));
        if (reliable_) qos.reliable(); else qos.best_effort();
        sub_ = create_subscription<Ping>("ping", qos, [this](const Ping& msg) { on_ping(msg); });
        timer_ = create_wall_timer(100ms, [this] { check_done(); });
        start_ = Clock::now();
    }

private:
    void on_ping(const Ping& msg) {
        // Both containers run on the same computer, so they share one clock.
        const double delay_ms = (now() - rclcpp::Time(msg.sent)).seconds() * 1000.0;
        if (msg.number >= 1 && msg.number <= static_cast<uint32_t>(count_) && !seen_[msg.number]) {
            seen_[msg.number] = true;
            ++got_;
        }
        delay_sum_ms_ += delay_ms;
        worst_ms_ = std::max(worst_ms_, delay_ms);
        last_ = Clock::now();
    }

    void check_done() {
        const bool quiet = got_ > 0 && Clock::now() - last_ > quiet_;
        const bool nothing = got_ == 0 && Clock::now() - start_ > timeout_;
        if (!quiet && !nothing) return;
        std::printf("RESULT receiver=%-11s got %3d/%d  lost %3d  avg delay %7.1f ms  worst %7.1f ms\n",
                    reliable_ ? "reliable" : "best effort", got_, count_, count_ - got_,
                    got_ ? delay_sum_ms_ / got_ : 0.0, worst_ms_);
        std::fflush(stdout);
        rclcpp::shutdown();
    }

    bool reliable_ = true;
    int count_ = 100;
    std::chrono::duration<double> timeout_{20.0};
    std::chrono::duration<double> quiet_{3.0};
    std::vector<bool> seen_;
    int got_ = 0;
    double delay_sum_ms_ = 0.0;
    double worst_ms_ = 0.0;
    Clock::time_point start_, last_;
    rclcpp::Subscription<Ping>::SharedPtr sub_;
    rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<Receiver>());
}
