// The values that the features accept. The camera checks them, and its
// description tells them to the application.
#pragma once

#include <cstdint>

namespace fault_lab {

struct IntegerRange {
  std::uint32_t min;
  std::uint32_t max;
  std::uint32_t step;

  constexpr bool contains(std::uint32_t value) const {
    return value >= min && value <= max && (value - min) % step == 0;
  }
};

struct FloatRange {
  double min;
  double max;

  // False for NaN, because every comparison with it is false.
  constexpr bool contains(double value) const {
    return value >= min && value <= max;
  }
};

constexpr IntegerRange kWidthRange = {64, 4096, 8};
constexpr IntegerRange kHeightRange = {64, 4096, 2};
constexpr IntegerRange kParamsLockedRange = {0, 1, 1};
constexpr FloatRange kExposureTimeRange = {1, 1'000'000};  // microseconds
constexpr FloatRange kFrameRateRange = {1, 1000};          // Hz

// The features with only one choice so far.
constexpr std::uint32_t kPixelFormatMono8 = 0x01080001;
constexpr std::uint32_t kAcquisitionModeContinuous = 0;
constexpr std::uint32_t kTestPatternHorizontalRampMoving = 0;

}  // namespace fault_lab
