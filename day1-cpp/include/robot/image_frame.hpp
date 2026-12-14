#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace robot {

// A 4 MB camera image whose copy and move functions count how often they run.
class ImageFrame {
public:
    static constexpr std::size_t kBytes = 1024 * 1024 * 4;  // 1024 x 1024 pixels x 4 bytes

    static inline int copies = 0;
    static inline int moves = 0;
    static void reset_counts() { copies = moves = 0; }

    ImageFrame() : pixels(kBytes, 0) {}

    // Copy: a second 4 MB block, every byte duplicated.
    ImageFrame(const ImageFrame& other) : pixels(other.pixels) { ++copies; }
    ImageFrame& operator=(const ImageFrame& other) {
        pixels = other.pixels;
        ++copies;
        return *this;
    }

    // Move: take other's block; other is left empty. noexcept matters (see line 8).
    ImageFrame(ImageFrame&& other) noexcept : pixels(std::move(other.pixels)) { ++moves; }
    ImageFrame& operator=(ImageFrame&& other) noexcept {
        pixels = std::move(other.pixels);
        ++moves;
        return *this;
    }

    ~ImageFrame() = default;

    std::vector<std::uint8_t> pixels;
};

}  // namespace robot
