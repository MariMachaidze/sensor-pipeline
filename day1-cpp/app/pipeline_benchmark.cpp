// Step 9: push 1,000 frames through a 3-step pipeline, copying vs moving.
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

#include "robot/image_frame.hpp"

using robot::ImageFrame;
using Clock = std::chrono::steady_clock;  // never jumps: right for measuring durations

constexpr int kFrames = 1000;
constexpr int kRuns = 5;

// Tells the compiler "assume this memory is used", so it can't delete the work as useless.
// (Without it, Release deleted the whole "capture only" loop and timed 0 ms.)
inline void do_not_optimize(const void* p) { asm volatile("" : : "r"(p) : "memory"); }

// ---- The pipeline. Every step takes its frame BY VALUE: it gets its own frame. ----

ImageFrame capture(int i) {  // the camera makes a new frame
    ImageFrame f;
    f.pixels[0] = static_cast<std::uint8_t>(i);
    return f;  // RVO: built directly in the caller's variable
}

ImageFrame stamp(ImageFrame f, int i) {  // step 1: write a timestamp into the frame
    f.pixels[1] = static_cast<std::uint8_t>(i);
    return f;
}

ImageFrame filter(ImageFrame f) {  // step 2: touch one pixel in every 4 KB
    for (std::size_t k = 0; k < f.pixels.size(); k += 4096) f.pixels[k] ^= 1;
    return f;
}

std::uint64_t publish(ImageFrame f) {  // step 3: "send" it: here, a small checksum
    do_not_optimize(f.pixels.data());
    return f.pixels[0] + f.pixels[1] + f.pixels[4096];
}

// ---- The two versions: the only difference is std::move ----

std::uint64_t run_copy_version() {
    std::uint64_t checksum = 0;
    for (int i = 0; i < kFrames; ++i) {
        ImageFrame frame = capture(i);
        ImageFrame stamped = stamp(frame, i);    // frame has a name -> copied in
        ImageFrame filtered = filter(stamped);   // copied in
        checksum += publish(filtered);           // copied in
    }
    return checksum;
}

std::uint64_t run_move_version() {
    std::uint64_t checksum = 0;
    for (int i = 0; i < kFrames; ++i) {
        ImageFrame frame = capture(i);
        ImageFrame stamped = stamp(std::move(frame), i);   // "done with frame" -> moved in
        ImageFrame filtered = filter(std::move(stamped));  // moved in
        checksum += publish(std::move(filtered));          // moved in
    }
    return checksum;
}

std::uint64_t run_capture_only() {  // baseline: just making the frames, no pipeline
    std::uint64_t checksum = 0;
    for (int i = 0; i < kFrames; ++i) {
        ImageFrame frame = capture(i);
        do_not_optimize(frame.pixels.data());
        checksum += frame.pixels[0];
    }
    return checksum;
}

// ---- Measuring properly: warm-up, repeat, average + best, use the result ----

template <typename Fn>
void measure(const char* name, Fn run) {
    std::uint64_t checksum = run();  // warm-up run, not timed

    ImageFrame::reset_counts();
    std::vector<double> times_ms;
    for (int r = 0; r < kRuns; ++r) {
        auto start = Clock::now();
        checksum += run();
        auto end = Clock::now();
        times_ms.push_back(std::chrono::duration<double, std::milli>(end - start).count());
    }

    double sum = 0, best = times_ms[0];
    for (double t : times_ms) {
        sum += t;
        if (t < best) best = t;
    }
    double avg = sum / kRuns;
    double copies = double(ImageFrame::copies) / (kRuns * kFrames);
    double moves = double(ImageFrame::moves) / (kRuns * kFrames);

    std::printf("| %-12s | %8.0f | %8.0f | %9.3f | %6.0f | %5.0f |   runs:", name, avg, best,
                avg / kFrames, copies, moves);
    for (double t : times_ms) std::printf(" %.0f", t);
    std::printf("   (checksum %llu)\n", static_cast<unsigned long long>(checksum));
}

int main() {
    std::printf("%d frames of %zu MB, %d timed runs each (after 1 warm-up run)\n\n", kFrames,
                ImageFrame::kBytes / (1024 * 1024), kRuns);
    std::printf("| version      |  avg ms  |  best ms | ms/frame  | copies | moves |\n");
    std::printf("|--------------|----------|----------|-----------|--------|-------|\n");
    measure("capture only", run_capture_only);
    measure("copy", run_copy_version);
    measure("move", run_move_version);
    return 0;
}
