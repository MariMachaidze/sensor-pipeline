// Step 15: a fast camera (30 pictures per second) and a slow detector (50 ms per picture
// = 20 per second), joined by 4 different queues. Prints how old the checked pictures were
// and where the extra pictures went.
// Usage: ./drop_demo [detector_ms]      (default 50)
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

#include "robot/bounded_queue.hpp"
#include "robot/drop_oldest_queue.hpp"

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr auto kCameraEvery = std::chrono::microseconds(33'334);   // about 30 pictures per second
constexpr auto kRunFor = 3s;                                        // 90 chances to take a picture
constexpr std::size_t kPictureBytes = 1920 * 1200 * 3;              // one r2b picture: 6.9 MB

// One camera picture. Copying is forbidden: if the queue ever tried to copy one,
// this file would not compile. So "move, never copy" is proven by the compiler.
struct Picture {
    Clock::time_point taken;
    std::vector<std::uint8_t> pixels;

    explicit Picture(Clock::time_point t) : taken(t), pixels(kPictureBytes) {}
    Picture(Picture&&) = default;
    Picture& operator=(Picture&&) = default;
    Picture(const Picture&) = delete;
    Picture& operator=(const Picture&) = delete;
};

struct Result {
    int took = 0;      // pictures the camera managed to hand to the queue
    int checked = 0;   // pictures the detector finished
    std::size_t thrown_out = 0, still_waiting = 0;
    std::vector<double> ages_ms;   // for each checked picture: camera -> detector picked it up
};

double ms(Clock::duration d) { return std::chrono::duration<double, std::milli>(d).count(); }

// The step 14 queue never throws anything out: it makes the camera wait instead.
std::size_t thrown_out_by(const robot::BoundedQueue<Picture>&) { return 0; }
std::size_t thrown_out_by(const robot::DropOldestQueue<Picture>& q) { return q.dropped(); }

template <typename Queue>
Result run(Queue& q, std::chrono::milliseconds detector_time) {
    Result r;   // camera writes only `took`, detector only `checked` and `ages_ms`: no shared field
    const auto start = Clock::now();
    const auto end = start + kRunFor;

    std::jthread detector([&] {
        while (auto picture = q.pop()) {
            r.ages_ms.push_back(ms(Clock::now() - picture->taken));
            std::this_thread::sleep_for(detector_time);   // pretend to run the model
            ++r.checked;
            if (Clock::now() >= end) break;
        }
        q.close();   // wakes the camera if it is stuck waiting for a seat (blocking queue)
    });
    std::jthread camera([&] {
        for (auto next = start; next < end;) {
            std::this_thread::sleep_until(next);
            if (q.push(Picture(Clock::now()))) ++r.took;   // the picture is moved in, never copied
            next += kCameraEvery;
            while (next < Clock::now()) next += kCameraEvery;   // a camera can't take a picture in the past
        }
        q.close();
    });
    detector.join();
    camera.join();

    r.thrown_out = thrown_out_by(q);
    while (q.pop()) ++r.still_waiting;   // closed queue: hands out what is left, then nothing
    return r;
}

void print_row(const char* name, Result r) {
    std::sort(r.ages_ms.begin(), r.ages_ms.end());
    const double median = r.ages_ms.empty() ? 0 : r.ages_ms[r.ages_ms.size() / 2];
    const double worst = r.ages_ms.empty() ? 0 : r.ages_ms.back();
    const double held_mb = r.still_waiting * kPictureBytes / 1e6;
    const bool adds_up = static_cast<std::size_t>(r.took) == r.checked + r.thrown_out + r.still_waiting;
    std::printf("%-29s %5d %8d %8zu %9zu %9.0f %7.0f %10.0f MB   %s\n", name, r.took, r.checked,
                r.thrown_out, r.still_waiting, median, worst, held_mb, adds_up ? "yes" : "NO");
}

int main(int argc, char** argv) {
    const auto detector_time = std::chrono::milliseconds(argc > 1 ? std::stoi(argv[1]) : 50);
    const int chances = static_cast<int>((kRunFor + kCameraEvery - 1us) / kCameraEvery);

    std::printf("camera: 1 picture every 33 ms for 3 s = %d chances | detector: %lld ms per picture"
                " | picture: %.1f MB\n\n", chances, static_cast<long long>(detector_time.count()),
                kPictureBytes / 1e6);
    std::printf("%-29s %5s %8s %8s %9s %9s %7s %13s   %s\n", "", "camera", "detector", "thrown",
                "still", "age (ms):", "", "memory held", "took = checked");
    std::printf("%-29s %5s %8s %8s %9s %9s %7s %13s   %s\n", "queue", "took", "checked", "out",
                "waiting", "median", "worst", "at the end", "+ thrown + waiting?");

    {
        robot::DropOldestQueue<Picture> q(1'000'000);   // so big it never fills = keep everything
        print_row("keep everything (no limit)", run(q, detector_time));
    }
    {
        robot::BoundedQueue<Picture> q(5);
        print_row("blocking, 5 seats (step 14)", run(q, detector_time));
    }
    {
        robot::DropOldestQueue<Picture> q(5);
        print_row("drop oldest, 5 seats", run(q, detector_time));
    }
    {
        robot::DropOldestQueue<Picture> q(1);
        print_row("drop oldest, 1 seat", run(q, detector_time));
    }
}
