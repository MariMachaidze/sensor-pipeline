// Day 3 step 4: the C++ twin of tools/detect_onnx.py. Same picture, same model, same printout,
// so Python and C++ can be compared line by line.
// Usage: ros2 run detector detect_picture /models/yolo11n.onnx /results/step1/frame.jpg [runs] [threads]
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <vector>

#include <opencv2/imgcodecs.hpp>

#include "detector/stats.hpp"
#include "detector/yolo.hpp"

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: detect_picture MODEL PICTURE [RUNS] [THREADS]\n");
        return 2;
    }
    const int runs = argc > 3 ? std::atoi(argv[3]) : 20;
    const int threads = argc > 4 ? std::atoi(argv[4]) : 0;   // 0 = ONNX Runtime picks
    try {
        const cv::Mat picture = cv::imread(argv[2]);   // OpenCV reads files as BGR
        if (picture.empty()) {
            std::fprintf(stderr, "cannot read %s\n", argv[2]);
            return 1;
        }
        detector::YoloDetector yolo(argv[1], threads);
        detector::StageTimes t;
        yolo.detect(picture, /*is_rgb=*/false, t);      // warm-up: the first run is slower
        std::printf("first run (warm-up): inference %.1f ms\n", t.inference);

        std::vector<double> pre, inference, post;
        std::vector<detector::Detection> found;
        for (int i = 0; i < runs; ++i) {
            found = yolo.detect(picture, false, t);
            pre.push_back(t.preprocess);
            inference.push_back(t.inference);
            post.push_back(t.postprocess);
        }
        for (const auto& d : found)
            std::printf("  %-12s %.2f   x %6.0f to %6.0f   y %6.0f to %6.0f   (%.0f x %.0f px)\n", d.name.c_str(),
                        d.score, d.x1, d.x2, d.y1, d.y2, d.x2 - d.x1, d.y2 - d.y1);
        std::printf("time per stage, median of %d runs: preprocess %.1f ms | inference %.1f ms | postprocess %.1f ms\n",
                    runs, detector::percentile(pre, 50), detector::percentile(inference, 50),
                    detector::percentile(post, 50));
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return 0;
}
