// Day 3 step 4: the three stages in C++. Compare with tools/detect_onnx.py: same steps, same numbers.
#include "detector/yolo.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <regex>
#include <stdexcept>

#include <opencv2/imgproc.hpp>

namespace detector {
namespace {

constexpr int kSize = 640;                    // the model's input is 640 x 640
constexpr float kGrey = 114.0f / 255.0f;      // the border colour ultralytics trained with

using Clock = std::chrono::steady_clock;      // steady = never jumps (the wall clock can, Day 2)
double ms_since(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

// ultralytics saves the names as Python text inside the .onnx file: "{0: 'person', 1: 'bicycle', ...}"
std::vector<std::string> parse_names(const std::string& text) {
    static const std::regex entry(R"((\d+):\s*'([^']*)')");
    std::vector<std::string> names;
    for (auto it = std::sregex_iterator(text.begin(), text.end(), entry); it != std::sregex_iterator(); ++it) {
        const auto id = std::stoul((*it)[1].str());
        if (names.size() <= id) names.resize(id + 1);
        names[id] = (*it)[2].str();
    }
    return names;
}

// Overlap: shared area / area covered by both. 0 = apart, 1 = the same box.
float iou(const Detection& a, const Detection& b) {
    const float w = std::max(0.0f, std::min(a.x2, b.x2) - std::max(a.x1, b.x1));
    const float h = std::max(0.0f, std::min(a.y2, b.y2) - std::max(a.y1, b.y1));
    const float shared = w * h;
    const float area_a = (a.x2 - a.x1) * (a.y2 - a.y1);
    const float area_b = (b.x2 - b.x1) * (b.y2 - b.y1);
    return shared / (area_a + area_b - shared + 1e-9f);
}

}  // namespace

YoloDetector::YoloDetector(const std::string& model_path, int threads, float min_score, float iou_limit)
    : env_(ORT_LOGGING_LEVEL_WARNING, "yolo"), min_score_(min_score), iou_limit_(iou_limit) {
    Ort::SessionOptions options;
    if (threads > 0) options.SetIntraOpNumThreads(threads);
    // All graph optimizations (Python's default too). Step 6 measures what they are worth.
    options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
    session_ = Ort::Session(env_, model_path.c_str(), options);   // throws Ort::Exception if the file is bad

    Ort::AllocatorWithDefaultOptions allocator;
    input_name_ = session_.GetInputNameAllocated(0, allocator).get();     // "images"
    output_name_ = session_.GetOutputNameAllocated(0, allocator).get();   // "output0"
    const std::vector<std::int64_t> shape = session_.GetInputTypeInfo(0).GetTensorTypeAndShapeInfo().GetShape();
    if (shape != std::vector<std::int64_t>{1, 3, kSize, kSize})
        throw std::runtime_error(model_path + ": expected input 1x3x640x640");
    if (auto text = session_.GetModelMetadata().LookupCustomMetadataMapAllocated("names", allocator))
        names_ = parse_names(text.get());
    if (names_.empty()) throw std::runtime_error(model_path + ": no class names inside (not a YOLO export?)");

    // The input memory is made ONCE. The tensor is only a label on it ("1x3x640x640 floats"),
    // so ONNX Runtime reads our vector directly, no copy.
    input_.resize(3 * kSize * kSize);
    const auto memory = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    input_tensor_ = Ort::Value::CreateTensor<float>(memory, input_.data(), input_.size(), shape.data(), shape.size());
}

std::vector<Detection> YoloDetector::detect(const cv::Mat& picture, bool is_rgb, StageTimes& times) {
    if (picture.empty() || picture.type() != CV_8UC3)
        throw std::invalid_argument("detect() needs an 8-bit picture with 3 colours");

    auto start = Clock::now();
    const Letterbox box = preprocess(picture, is_rgb);
    times.preprocess = ms_since(start);

    start = Clock::now();
    const char* inputs[] = {input_name_.c_str()};
    const char* outputs[] = {output_name_.c_str()};
    std::vector<Ort::Value> result = session_.Run(Ort::RunOptions{nullptr}, inputs, &input_tensor_, 1, outputs, 1);
    times.inference = ms_since(start);

    start = Clock::now();
    const std::vector<std::int64_t> shape = result[0].GetTensorTypeAndShapeInfo().GetShape();   // 1 x 84 x 8400
    auto found = postprocess(result[0].GetTensorData<float>(), shape[2], box, picture.cols, picture.rows);
    times.postprocess = ms_since(start);
    return found;
}

YoloDetector::Letterbox YoloDetector::preprocess(const cv::Mat& picture, bool is_rgb) {
    // 1920x1200 -> scale 1/3 -> 640x400, with 120 grey rows above and 120 below.
    Letterbox box;
    box.scale = std::min(static_cast<double>(kSize) / picture.cols, static_cast<double>(kSize) / picture.rows);
    const int new_w = static_cast<int>(std::lround(picture.cols * box.scale));
    const int new_h = static_cast<int>(std::lround(picture.rows * box.scale));
    box.left = (kSize - new_w) / 2;
    box.top = (kSize - new_h) / 2;
    cv::resize(picture, resized_, cv::Size(new_w, new_h), 0, 0, cv::INTER_LINEAR);

    // Bytes in rows of R,G,B,R,G,B... -> three separate planes of floats 0-1 (the model wants
    // all reds, then all greens, then all blues). Python did this with transpose + / 255.
    std::fill(input_.begin(), input_.end(), kGrey);
    float* red = input_.data();
    float* green = red + kSize * kSize;
    float* blue = green + kSize * kSize;
    const int r = is_rgb ? 0 : 2;                   // where red sits in each pixel
    const int b = is_rgb ? 2 : 0;
    for (int y = 0; y < new_h; ++y) {
        const std::uint8_t* pixel = resized_.ptr<std::uint8_t>(y);
        const int row = (y + box.top) * kSize + box.left;
        for (int x = 0; x < new_w; ++x, pixel += 3) {
            red[row + x] = pixel[r] / 255.0f;
            green[row + x] = pixel[1] / 255.0f;
            blue[row + x] = pixel[b] / 255.0f;
        }
    }
    return box;
}

std::vector<Detection> YoloDetector::postprocess(const float* output, std::int64_t candidates,
                                                 const Letterbox& box, int width, int height) const {
    // output = 84 rows x 8400 columns. Column i = candidate i.
    // Rows 0-3: its box (centre x, centre y, width, height in 640x640). Rows 4-83: one score per class.
    const auto at = [&](std::int64_t row, std::int64_t i) { return output[row * candidates + i]; };
    const int classes = static_cast<int>(names_.size());

    // 1. Keep the candidates whose best class score is above min_score (0.25).
    std::vector<Detection> confident;
    for (std::int64_t i = 0; i < candidates; ++i) {
        int best = 0;
        float score = at(4, i);
        for (int c = 1; c < classes; ++c) {
            if (at(4 + c, i) > score) {
                score = at(4 + c, i);
                best = c;
            }
        }
        if (score <= min_score_) continue;
        const float cx = at(0, i), cy = at(1, i), w = at(2, i), h = at(3, i);
        confident.push_back({best, {}, score, cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2});
    }

    // 2. NMS: best first; drop a box if a kept box of the SAME class overlaps it more than iou_limit.
    std::stable_sort(confident.begin(), confident.end(),
                     [](const Detection& a, const Detection& b) { return a.score > b.score; });
    std::vector<Detection> kept;
    for (const Detection& d : confident) {
        const bool duplicate = std::any_of(kept.begin(), kept.end(), [&](const Detection& k) {
            return k.class_id == d.class_id && iou(k, d) > iou_limit_;
        });
        if (!duplicate) kept.push_back(d);
    }

    // 3. Undo the letterbox: remove the grey border, scale back up, stay inside the picture.
    const auto back = [&](float v, int pad, int limit) {
        return static_cast<float>(std::clamp((v - pad) / box.scale, 0.0, static_cast<double>(limit)));
    };
    for (Detection& d : kept) {
        d.x1 = back(d.x1, box.left, width);
        d.x2 = back(d.x2, box.left, width);
        d.y1 = back(d.y1, box.top, height);
        d.y2 = back(d.y2, box.top, height);
        d.name = names_[d.class_id];
    }
    return kept;
}

}  // namespace detector
