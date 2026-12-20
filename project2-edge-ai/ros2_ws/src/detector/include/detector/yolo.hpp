// Day 3 step 4: the step-1 Python detector (tools/detect_onnx.py), rewritten in C++ for the robot.
// The same three stages, the same numbers:
//   preprocess   picture (1920x1200) -> letterbox 640x640 -> 1x3x640x640 floats 0-1, RGB
//   inference    ONNX Runtime runs the model -> 1x84x8400
//   postprocess  keep scores > 0.25 -> NMS (same class, IoU > 0.7) -> undo the letterbox
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <onnxruntime_cxx_api.h>
#include <opencv2/core.hpp>

namespace detector {

struct Detection {
    int class_id = 0;
    std::string name;             // "person"
    float score = 0;              // 0-1
    float x1 = 0, y1 = 0;         // top-left corner, in pixels of the ORIGINAL picture
    float x2 = 0, y2 = 0;         // bottom-right corner
};

struct StageTimes {               // milliseconds, for ONE picture
    double preprocess = 0;
    double inference = 0;
    double postprocess = 0;
};

class YoloDetector {
public:
    // Slow (reads the file, plans the math): make ONE detector at start, never one per picture.
    // threads = 0: ONNX Runtime picks (one per CPU core).
    explicit YoloDetector(const std::string& model_path, int threads = 0,
                          float min_score = 0.25f, float iou_limit = 0.7f);

    // picture: 8-bit, 3 colours (CV_8UC3), any size. is_rgb: true for "rgb8" (the r2b camera),
    // false for "bgr8" (pictures read by OpenCV). Fills `times` with the time of each stage.
    std::vector<Detection> detect(const cv::Mat& picture, bool is_rgb, StageTimes& times);

    const std::vector<std::string>& names() const { return names_; }

private:
    struct Letterbox {            // how the picture was squeezed into 640x640, to undo it later
        double scale = 1;
        int left = 0, top = 0;
    };
    Letterbox preprocess(const cv::Mat& picture, bool is_rgb);
    std::vector<Detection> postprocess(const float* output, std::int64_t candidates,
                                       const Letterbox& box, int width, int height) const;

    // ORDER MATTERS (like step 2's loader_): env_ must be made first and destroyed last.
    Ort::Env env_;
    Ort::Session session_{nullptr};
    std::string input_name_, output_name_;
    std::vector<std::string> names_;   // the 80 class names, read from the .onnx file
    std::vector<float> input_;         // 1x3x640x640 floats: made ONCE, refilled for every picture
    Ort::Value input_tensor_{nullptr}; // ONNX Runtime's view of input_ (no copy)
    cv::Mat resized_;                  // reused too: no new memory per picture
    float min_score_;
    float iou_limit_;
};

}  // namespace detector
