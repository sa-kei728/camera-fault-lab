// The values that the features accept. The camera checks them, and its
// description tells them to the application.
#pragma once

#include <array>
#include <cstddef>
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

// A part of a whole, but never all of it.
struct FractionRange {
  constexpr bool contains(double value) const {
    return value >= 0 && value < 1;
  }
};

// The value of an enumeration, and the name that applications see.
struct Choice {
  const char* name;
  std::uint32_t value;
};

template <std::size_t Count>
struct Choices {
  std::array<Choice, Count> entries;

  constexpr bool contains(std::uint32_t value) const {
    for (const Choice& entry : entries) {
      if (entry.value == value) {
        return true;
      }
    }
    return false;
  }
};

constexpr IntegerRange kWidthRange = {64, 4096, 8};
constexpr IntegerRange kHeightRange = {64, 4096, 2};
constexpr IntegerRange kParamsLockedRange = {0, 1, 1};
constexpr FloatRange kExposureTimeRange = {1, 1'000'000};  // microseconds
constexpr FloatRange kFrameRateRange = {1, 1000};          // Hz

// Of the failures.
constexpr FractionRange kFilledRange = {};
constexpr IntegerRange kStallRange = {1, 600'000, 1};  // milliseconds

constexpr std::uint32_t kPixelFormatMono8 = 0x01080001;
constexpr std::uint32_t kAcquisitionModeContinuous = 0;
constexpr std::uint32_t kTestPatternHorizontalRampMoving = 0;
constexpr std::uint32_t kTestPatternVerticalLineMoving = 1;
constexpr std::uint32_t kTestPatternFrameCounter = 2;
constexpr std::uint32_t kTestPatternOff = 3;

constexpr Choices<1> kPixelFormats = {{{{"Mono8", kPixelFormatMono8}}}};
constexpr Choices<1> kAcquisitionModes = {
    {{{"Continuous", kAcquisitionModeContinuous}}}};
constexpr Choices<3> kTestPatterns = {
    {{{"GreyHorizontalRampMoving", kTestPatternHorizontalRampMoving},
      {"VerticalLineMoving", kTestPatternVerticalLineMoving},
      {"FrameCounter", kTestPatternFrameCounter}}}};
// With a video, there is no pattern to choose.
constexpr Choices<1> kTestPatternsOfVideo = {{{{"Off", kTestPatternOff}}}};

}  // namespace fault_lab
