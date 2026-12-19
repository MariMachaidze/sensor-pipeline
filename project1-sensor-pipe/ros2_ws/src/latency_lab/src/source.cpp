// Day 2 step 10: a fake sensor that sends `count` messages of exactly `size_bytes`, each stamped
// with the time it was sent. It is a COMPONENT: it can run as its own program or be loaded,
// together with other components, into one program.
#include <chrono>
#include <memory>

#include "rclcpp/rclcpp.hpp"
#include "rclcpp_components/register_node_macro.hpp"
#include "robot_msgs/msg/ping.hpp"

namespace latency_lab {

using robot_msgs::msg::Ping;

class Source : public rclcpp::Node {
public:
    // A component gets its settings as NodeOptions, including "intra-process on or off".
    explicit Source(const rclcpp::NodeOptions& options) : Node("source", options) {
        size_ = declare_parameter("size_bytes", 1024);
        count_ = declare_parameter("count", 100);
        const double rate_hz = declare_parameter("rate_hz", 20.0);
        // After a receiver appears, wait this many ticks before the first message (let discovery settle).
        warmup_ticks_ = declare_parameter("warmup_ticks", 20);

        pub_ = create_publisher<Ping>("ping", rclcpp::QoS(10).reliable());
        timer_ = create_wall_timer(std::chrono::duration<double>(1.0 / rate_hz), [this] { tick(); });
    }

private:
    void tick() {
        // No receiver yet: don't send into the void. (Counts both kinds of receivers.)
        if (pub_->get_subscription_count() + pub_->get_intra_process_subscription_count() == 0) return;
        if (warmup_ticks_ > 0) { --warmup_ticks_; return; }
        if (sent_ == count_) { timer_->cancel(); return; }

        // A brand-new message every time: in zero-copy mode we GIVE it away and never see it again.
        auto msg = std::make_unique<Ping>();
        msg->number = static_cast<uint32_t>(++sent_);
        msg->payload.resize(static_cast<std::size_t>(size_));   // fill BEFORE the stopwatch starts
        msg->sent = now();                                       // stopwatch starts here
        pub_->publish(std::move(msg));                           // hand it over (unique_ptr)
    }

    rclcpp::Publisher<Ping>::SharedPtr pub_;
    rclcpp::TimerBase::SharedPtr timer_;
    int64_t size_ = 0, count_ = 0, warmup_ticks_ = 0, sent_ = 0;
};

}  // namespace latency_lab

// Makes the class loadable into a component container by its name "latency_lab::Source".
RCLCPP_COMPONENTS_REGISTER_NODE(latency_lab::Source)
