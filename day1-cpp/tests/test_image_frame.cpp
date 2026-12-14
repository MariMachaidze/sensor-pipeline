#include <gtest/gtest.h>

#include <utility>
#include <vector>

#include "robot/image_frame.hpp"

using robot::ImageFrame;

namespace {
ImageFrame make_frame() {
    ImageFrame f;
    return f;
}
void by_value(ImageFrame) {}
void by_ref(const ImageFrame&) {}
}  // namespace

// Checks the count of copies and moves since the last check, then resets.
#define EXPECT_COUNTS(c, m)                    \
    EXPECT_EQ(ImageFrame::copies, c) << "copies"; \
    EXPECT_EQ(ImageFrame::moves, m) << "moves";   \
    ImageFrame::reset_counts()

TEST(CopyCounter, EveryLineMatchesThePrediction) {
    ImageFrame a;
    ImageFrame::reset_counts();

    ImageFrame b = a;                EXPECT_COUNTS(1, 0);
    ImageFrame c = std::move(a);     EXPECT_COUNTS(0, 1);
    EXPECT_EQ(a.pixels.size(), 0u);  // moved-from: empty
    EXPECT_EQ(c.pixels.size(), ImageFrame::kBytes);
    ImageFrame d = make_frame();     EXPECT_COUNTS(0, 0);  // RVO
    by_value(b);                     EXPECT_COUNTS(1, 0);
    by_ref(b);                       EXPECT_COUNTS(0, 0);
    by_value(std::move(b));          EXPECT_COUNTS(0, 1);

    std::vector<ImageFrame> v;
    v.push_back(c);                  EXPECT_COUNTS(1, 0);
    v.push_back(std::move(d));       EXPECT_COUNTS(0, 2);  // the new one + the old one moved to the bigger box
}

TEST(CopyCounter, CopyIsIndependent) {
    ImageFrame a;
    ImageFrame b = a;                              // copy
    b.pixels[0] = 255;                             // change the copy...
    EXPECT_EQ(a.pixels[0], 0);                     // ...the original is untouched
    EXPECT_NE(a.pixels.data(), b.pixels.data());   // two different 4 MB blocks in memory
}

TEST(CopyCounter, ReserveAvoidsTheExtraMove) {
    std::vector<ImageFrame> v;
    v.reserve(2);  // make room for 2 up front: no bigger box needed later
    ImageFrame::reset_counts();
    v.push_back(ImageFrame{});
    v.push_back(ImageFrame{});
    EXPECT_COUNTS(0, 2);  // just one move per frame
}

TEST(CopyCounter, EmplaceBackBuildsInPlace) {
    std::vector<ImageFrame> v;
    v.reserve(1);
    ImageFrame::reset_counts();
    v.emplace_back();  // the frame is built directly inside the vector
    EXPECT_COUNTS(0, 0);
}
