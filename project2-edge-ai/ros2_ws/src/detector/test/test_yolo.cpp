// Day 3 step 4 tests. The answer key: on the step-1 picture, the C++ detector must find what the
// Python detector (tools/detect_onnx.py) found: 2 people, scores 0.8825 and 0.8646.
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include "detector/yolo.hpp"

namespace {

std::string setting(const char* name, const char* fallback) {
    const char* value = std::getenv(name);
    return value ? value : fallback;
}
const std::string kModel = setting("YOLO_MODEL", "/models/yolo11n.onnx");
const std::string kPicture = setting("STEP1_PICTURE", "/results/step1/frame.jpg");

class Yolo : public ::testing::Test {
protected:
    void SetUp() override {
        if (!std::filesystem::exists(kModel)) GTEST_SKIP() << "no model at " << kModel;
        if (!std::filesystem::exists(kPicture)) GTEST_SKIP() << "no picture at " << kPicture;
        yolo_ = std::make_unique<detector::YoloDetector>(kModel);
        bgr_ = cv::imread(kPicture);
    }
    std::vector<detector::Detection> detect(const cv::Mat& picture, bool is_rgb) {
        detector::StageTimes t;
        return yolo_->detect(picture, is_rgb, t);
    }
    std::unique_ptr<detector::YoloDetector> yolo_;
    cv::Mat bgr_;   // HAWK picture #75, 1920x1200, as OpenCV reads it (BGR)
};

struct Box {
    float score, x1, y1, x2, y2;
};
// What Python found in step 1 (detect_onnx.py, same .onnx file, same picture).
const Box kPython[] = {{0.8825f, 941.5f, 105.4f, 1143.1f, 765.3f},
                       {0.8646f, 724.8f, 98.1f, 937.8f, 777.0f}};

}  // namespace

TEST_F(Yolo, ReadsTheEightyClassNamesFromTheModelFile) {
    ASSERT_EQ(yolo_->names().size(), 80u);
    EXPECT_EQ(yolo_->names()[0], "person");
    EXPECT_EQ(yolo_->names()[79], "toothbrush");
}

TEST_F(Yolo, FindsWhatPythonFoundOnTheStep1Picture) {
    const auto found = detect(bgr_, /*is_rgb=*/false);
    ASSERT_EQ(found.size(), 2u);
    for (int i = 0; i < 2; ++i) {
        SCOPED_TRACE("person " + std::to_string(i));
        EXPECT_EQ(found[i].name, "person");
        EXPECT_NEAR(found[i].score, kPython[i].score, 0.005);   // half a percent
        EXPECT_NEAR(found[i].x1, kPython[i].x1, 1.5);           // 1.5 pixels of 1920
        EXPECT_NEAR(found[i].y1, kPython[i].y1, 1.5);
        EXPECT_NEAR(found[i].x2, kPython[i].x2, 1.5);
        EXPECT_NEAR(found[i].y2, kPython[i].y2, 1.5);
    }
}

TEST_F(Yolo, RgbAndBgrGiveTheSameAnswer) {   // the r2b camera sends rgb8, OpenCV files are BGR
    cv::Mat rgb;
    cv::cvtColor(bgr_, rgb, cv::COLOR_BGR2RGB);
    const auto from_bgr = detect(bgr_, false);
    const auto from_rgb = detect(rgb, true);
    ASSERT_EQ(from_bgr.size(), from_rgb.size());
    for (std::size_t i = 0; i < from_bgr.size(); ++i) {
        EXPECT_FLOAT_EQ(from_bgr[i].score, from_rgb[i].score);
        EXPECT_FLOAT_EQ(from_bgr[i].x1, from_rgb[i].x1);
    }
}

TEST_F(Yolo, WrongColourOrderChangesTheAnswer) {   // why the rgb8/bgr8 flag matters
    const auto right = detect(bgr_, false);
    const auto swapped = detect(bgr_, true);   // lie: say BGR bytes are RGB
    ASSERT_FALSE(right.empty());
    const bool same = swapped.size() == right.size() &&
                      std::abs(swapped[0].score - right[0].score) < 0.001f;
    EXPECT_FALSE(same) << "red and blue swapped, yet the same scores: the flag is ignored";
}

TEST_F(Yolo, HalfSizePictureGivesHalfSizeBoxes) {   // the letterbox math for another size (video camera: 960x600)
    cv::Mat half;
    cv::resize(bgr_, half, {960, 600}, 0, 0, cv::INTER_AREA);
    auto found = detect(half, false);
    ASSERT_EQ(found.size(), 2u);
    // Scores move a little at a new size, so the order can flip: match the people by position.
    if (found[0].x1 < found[1].x1) std::swap(found[0], found[1]);   // kPython[0] is the one on the right
    for (int i = 0; i < 2; ++i) {
        SCOPED_TRACE("person " + std::to_string(i));
        EXPECT_NEAR(found[i].x1, kPython[i].x1 / 2, 3.0);
        EXPECT_NEAR(found[i].y1, kPython[i].y1 / 2, 3.0);
        EXPECT_NEAR(found[i].x2, kPython[i].x2 / 2, 3.0);
        EXPECT_NEAR(found[i].y2, kPython[i].y2 / 2, 3.0);
    }
}

TEST_F(Yolo, GreyPictureFindsNothing) {
    EXPECT_TRUE(detect(cv::Mat(1200, 1920, CV_8UC3, cv::Scalar::all(114)), true).empty());
}

TEST_F(Yolo, RefusesAPictureWithoutThreeColours) {
    EXPECT_THROW(detect(cv::Mat(1200, 1920, CV_8UC1, cv::Scalar(0)), true), std::invalid_argument);
}

TEST(YoloModel, MissingModelFileThrowsAClearError) {
    try {
        detector::YoloDetector yolo("/nowhere/model.onnx");
        FAIL() << "no exception";
    } catch (const std::exception& e) {
        EXPECT_NE(std::string(e.what()).find("nowhere"), std::string::npos) << e.what();
    }
}
