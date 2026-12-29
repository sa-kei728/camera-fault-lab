#include "camera/pattern.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>

namespace fault_lab {
namespace {

constexpr std::uint8_t kBlack = 0;
constexpr std::uint8_t kWhite = 255;

// A digit has 5 x 7 cells. With the gap after it, it takes 6 columns. The box
// has one more column on the left, and one more row above and below.
constexpr std::uint32_t kGlyphRows = 7;
constexpr std::uint32_t kDigitColumns = 6;
constexpr std::uint32_t kBoxRows = kGlyphRows + 2;
constexpr std::size_t kUsualDigits = 6;

// One byte for each row. The leftmost cell is bit 4.
constexpr std::array<std::array<std::uint8_t, kGlyphRows>, 10> kGlyphs = {{
    {0b01110, 0b10001, 0b10011, 0b10101, 0b11001, 0b10001, 0b01110},
    {0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110},
    {0b01110, 0b10001, 0b00001, 0b00010, 0b00100, 0b01000, 0b11111},
    {0b11111, 0b00010, 0b00100, 0b00010, 0b00001, 0b10001, 0b01110},
    {0b00010, 0b00110, 0b01010, 0b10010, 0b11111, 0b00010, 0b00010},
    {0b11111, 0b10000, 0b11110, 0b00001, 0b00001, 0b10001, 0b01110},
    {0b00110, 0b01000, 0b10000, 0b11110, 0b10001, 0b10001, 0b01110},
    {0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b01000, 0b01000},
    {0b01110, 0b10001, 0b10001, 0b01110, 0b10001, 0b10001, 0b01110},
    {0b01110, 0b10001, 0b10001, 0b01111, 0b00001, 0b00010, 0b01100},
}};

// At least kUsualDigits digits. Where they do not fit, the last ones stay.
std::string digits_of(std::uint64_t number, std::uint32_t width) {
  std::string digits = std::to_string(number);
  if (digits.size() < kUsualDigits) {
    digits.insert(0, kUsualDigits - digits.size(), '0');
  }
  const std::size_t room = (width - 1) / kDigitColumns;
  return digits.size() > room ? digits.substr(digits.size() - room) : digits;
}

// The column and the row count from the corner of the box.
bool is_lit(const std::string& digits, std::uint32_t column,
            std::uint32_t row) {
  const std::uint32_t cell = column % kDigitColumns;
  if (cell == 0 || row == 0 || row > kGlyphRows) {
    return false;
  }
  const auto digit =
      static_cast<std::size_t>(digits.at(column / kDigitColumns) - '0');
  const std::uint32_t bits = kGlyphs.at(digit).at(row - 1);
  return ((bits >> (kDigitColumns - 1 - cell)) & 1U) != 0;
}

}  // namespace

void draw_ramp(std::uint64_t number, const Image& image) {
  std::uint8_t* out = image.pixels;
  for (std::uint32_t y = 0; y < image.height; ++y) {
    for (std::uint32_t x = 0; x < image.width; ++x) {
      *out++ = static_cast<std::uint8_t>(x + number);
    }
  }
}

void draw_line(std::uint64_t number, const Image& image) {
  const std::size_t width = image.width;
  std::fill_n(image.pixels, width * image.height, kBlack);
  for (std::size_t y = 0; y < image.height; ++y) {
    image.pixels[y * width + number % width] = kWhite;
  }
}

void draw_counter(std::uint64_t number, const Image& image) {
  draw_ramp(number, image);
  const std::string digits = digits_of(number, image.width);
  const std::uint32_t columns =
      static_cast<std::uint32_t>(digits.size()) * kDigitColumns + 1;
  const std::uint32_t scale =
      std::max(1U, std::min(image.width / columns, image.height / kBoxRows));
  const std::uint32_t left = (image.width - columns * scale) / 2;
  const std::uint32_t top = (image.height - kBoxRows * scale) / 2;
  for (std::uint32_t y = 0; y < kBoxRows * scale; ++y) {
    std::uint8_t* const row =
        image.pixels + std::size_t{top + y} * image.width + left;
    for (std::uint32_t x = 0; x < columns * scale; ++x) {
      row[x] = is_lit(digits, x / scale, y / scale) ? kWhite : kBlack;
    }
  }
}

}  // namespace fault_lab
