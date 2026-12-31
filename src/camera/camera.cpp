#include "camera/camera.h"

#include <array>
#include <cmath>
#include <cstring>

#include "camera/description.h"
#include "camera/pattern.h"
#include "camera/range.h"

namespace fault_lab {
namespace {

static_assert(sizeof(double) == kFloatBytes);

std::uint64_t to_bits(double value) {
  std::uint64_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  return bits;
}

double from_bits(std::uint64_t bits) {
  double value = 0;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

std::uint64_t from_little_endian(const void* data, std::size_t size) {
  std::array<std::uint8_t, kFloatBytes> bytes{};
  std::memcpy(bytes.data(), data, size);
  std::uint64_t value = 0;
  for (std::size_t i = 0; i < bytes.size(); ++i) {
    value |= static_cast<std::uint64_t>(bytes.at(i)) << (8 * i);
  }
  return value;
}

template <typename Range, typename Value>
Access store(const Range& range, Value value, Value& target) {
  if (!range.contains(value)) {
    return Access::kInvalidValue;
  }
  target = value;
  return Access::kOk;
}

// For a feature with one choice: applications often write what is there.
Access accept_only(std::uint32_t choice, std::uint32_t value) {
  return value == choice ? Access::kOk : Access::kInvalidValue;
}

// The range of a size. The pixels of a video have only one.
IntegerRange range_of(const IntegerRange& all, std::uint32_t size,
                      const CameraSettings& settings) {
  return settings.video ? IntegerRange{size, size, all.step} : all;
}

}  // namespace

Camera::Camera(const CameraSettings& settings)
    : video_(settings.video),
      width_range_(range_of(kWidthRange, settings.width, settings)),
      height_range_(range_of(kHeightRange, settings.height, settings)),
      description_(
          make_description(width_range_, height_range_, video_ != nullptr)),
      frame_rate_(settings.frame_rate),
      width_(settings.width),
      height_(settings.height),
      test_pattern_(settings.test_pattern) {}

Access Camera::read(std::uint64_t address, void* out, std::size_t size) const {
  if (is_inside(address, size, kDescriptionAddress, description_.size())) {
    std::memcpy(out, description_.data() + (address - kDescriptionAddress),
                size);
    return Access::kOk;
  }
  std::array<std::uint8_t, kAllRegisterBytes> bytes{};
  if (!is_inside(address, size, kFirstRegister, bytes.size())) {
    return Access::kInvalidAddress;
  }
  const auto put = [&bytes](Register target, std::uint64_t value) {
    const std::size_t start =
        static_cast<std::uint64_t>(target) - kFirstRegister;
    for (std::size_t i = 0; i < register_bytes(target); ++i) {
      bytes.at(start + i) = static_cast<std::uint8_t>(value >> (8 * i));
    }
  };
  // The two commands are not here, so they always read as 0.
  put(Register::kExposureTime, to_bits(exposure_time_));
  put(Register::kAcquisitionFrameRate, to_bits(frame_rate_));
  put(Register::kWidth, width_);
  put(Register::kHeight, height_);
  put(Register::kPixelFormat, kPixelFormatMono8);
  put(Register::kPayloadSize, payload_size());
  put(Register::kTestPattern, test_pattern_);
  put(Register::kAcquisitionMode, kAcquisitionModeContinuous);
  put(Register::kParamsLocked, params_locked_);
  std::memcpy(out, bytes.data() + (address - kFirstRegister), size);
  return Access::kOk;
}

Access Camera::write(std::uint64_t address, const void* data,
                     std::size_t size) {
  // The range comes first: Register is too small for every address.
  if (!is_inside(address, size, kFirstRegister, kAllRegisterBytes)) {
    return Access::kInvalidAddress;
  }
  const auto target = static_cast<Register>(address);
  if (size != register_bytes(target)) {
    return Access::kInvalidAddress;
  }
  if (is_locked(target)) {
    return Access::kLocked;
  }
  const std::uint64_t bits = from_little_endian(data, size);
  if (size == kFloatBytes) {
    return write_float(target, from_bits(bits));
  }
  return write_integer(target, static_cast<std::uint32_t>(bits));
}

Access Camera::write_float(Register target, double value) {
  switch (target) {
    case Register::kExposureTime:
      return store(kExposureTimeRange, value, exposure_time_);
    case Register::kAcquisitionFrameRate:
      return store(kFrameRateRange, value, frame_rate_);
    default:
      return Access::kInvalidAddress;
  }
}

Access Camera::write_integer(Register target, std::uint32_t value) {
  switch (target) {
    case Register::kWidth:
      return store(width_range_, value, width_);
    case Register::kHeight:
      return store(height_range_, value, height_);
    case Register::kPixelFormat:
      return accept_only(kPixelFormatMono8, value);
    case Register::kPayloadSize:
      return Access::kNotWritable;
    case Register::kTestPattern:
      return video_ ? accept_only(kTestPatternOff, value)
                    : store(kTestPatterns, value, test_pattern_);
    case Register::kAcquisitionMode:
      return accept_only(kAcquisitionModeContinuous, value);
    case Register::kAcquisitionStart:
      acquiring_ = true;
      return Access::kOk;
    case Register::kAcquisitionStop:
      acquiring_ = false;
      return Access::kOk;
    case Register::kParamsLocked:
      return store(kParamsLockedRange, value, params_locked_);
    default:
      return Access::kInvalidAddress;
  }
}

bool Camera::is_locked(Register target) const {
  return is_fixed_while_acquiring(target) &&
         (params_locked_ != 0 || acquiring_ || streaming_);
}

std::uint64_t Camera::time_of(std::uint64_t number) const {
  constexpr double kNsPerSecond = 1e9;
  return static_cast<std::uint64_t>(
      std::llround(static_cast<double>(number) * kNsPerSecond / frame_rate_));
}

void Camera::render(std::uint64_t number, std::uint8_t* out) const {
  if (video_) {
    video_->read((number - 1) % video_->count(), out);
    return;
  }
  const Image image = {width_, height_, out};
  switch (test_pattern_) {
    case kTestPatternVerticalLineMoving:
      return draw_line(number, image);
    case kTestPatternFrameCounter:
      return draw_counter(number, image);
    default:
      return draw_ramp(number, image);
  }
}

}  // namespace fault_lab
