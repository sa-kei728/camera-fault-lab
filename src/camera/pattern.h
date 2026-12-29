// The test patterns. A pixel depends only on the pattern, its position, and the
// number of the image, so that a test can calculate every image itself.
#pragma once

#include <cstdint>

namespace fault_lab {

struct Image {
  std::uint32_t width;
  std::uint32_t height;
  std::uint8_t* pixels;  // width * height bytes, row after row
};

// A gradient: (x + number) % 256.
void draw_ramp(std::uint64_t number, const Image& image);

// Black, with one white column at x = number % width.
void draw_line(std::uint64_t number, const Image& image);

// The gradient, and on it the number in white digits on a black box.
void draw_counter(std::uint64_t number, const Image& image);

}  // namespace fault_lab
