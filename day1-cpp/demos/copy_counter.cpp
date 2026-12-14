// Step 8: count the copies and moves of a 4 MB frame, line by line.
#include <cstdio>
#include <utility>
#include <vector>

#include "robot/image_frame.hpp"

using robot::ImageFrame;

ImageFrame make_frame() {
    ImageFrame f;
    return f;
}
void by_value(ImageFrame) {}
void by_ref(const ImageFrame&) {}

static void report(const char* line) {
    std::printf("%-34s %d copies, %d moves\n", line, ImageFrame::copies, ImageFrame::moves);
    ImageFrame::reset_counts();
}

// The same frame, but its move is NOT marked noexcept.
struct RiskyFrame {
    static inline int copies = 0, moves = 0;
    std::vector<std::uint8_t> pixels = std::vector<std::uint8_t>(ImageFrame::kBytes);
    RiskyFrame() = default;
    RiskyFrame(const RiskyFrame& o) : pixels(o.pixels) { ++copies; }
    RiskyFrame(RiskyFrame&& o) : pixels(std::move(o.pixels)) { ++moves; }  // no noexcept!
};

int main() {
    ImageFrame a;
    ImageFrame::reset_counts();

    ImageFrame b = a;                report("1  ImageFrame b = a;");
    ImageFrame c = std::move(a);     report("2  ImageFrame c = std::move(a);");
    std::printf("   bonus: after line 2, a.pixels has %zu bytes (c has %zu)\n",
                a.pixels.size(), c.pixels.size());
    ImageFrame d = make_frame();     report("3  ImageFrame d = make_frame();");
    by_value(b);                     report("4  by_value(b);");
    by_ref(b);                       report("5  by_ref(b);");
    by_value(std::move(b));          report("6  by_value(std::move(b));");

    std::vector<ImageFrame> v;
    v.push_back(c);                  report("7  v.push_back(c);");
    v.push_back(std::move(d));       report("8  v.push_back(std::move(d));");

    std::printf("\nline 8 again, with a frame whose move is NOT noexcept:\n");
    std::vector<RiskyFrame> r;
    r.push_back(RiskyFrame{});
    RiskyFrame::copies = RiskyFrame::moves = 0;
    r.push_back(RiskyFrame{});
    std::printf("%-34s %d copies, %d moves\n", "8b r.push_back(RiskyFrame{});",
                RiskyFrame::copies, RiskyFrame::moves);
    return 0;
}
