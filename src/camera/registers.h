// The registers of the camera. The camera and its description both use them.
// All are little endian: floats of 8 bytes first, then unsigned integers of 4.
#pragma once

#include <cstddef>
#include <cstdint>

namespace fault_lab {

constexpr std::size_t kFloatBytes = 8;
constexpr std::size_t kIntegerBytes = 4;
constexpr std::uint64_t kFirstRegister = 0x1000;

enum class Register : std::uint16_t {
  kExposureTime = kFirstRegister,
  kAcquisitionFrameRate = kExposureTime + kFloatBytes,
  kWidth = kAcquisitionFrameRate + kFloatBytes,
  kHeight = kWidth + kIntegerBytes,
  kPixelFormat = kHeight + kIntegerBytes,
  kPayloadSize = kPixelFormat + kIntegerBytes,
  kTestPattern = kPayloadSize + kIntegerBytes,
  kAcquisitionMode = kTestPattern + kIntegerBytes,
  kAcquisitionStart = kAcquisitionMode + kIntegerBytes,
  kAcquisitionStop = kAcquisitionStart + kIntegerBytes,
  kParamsLocked = kAcquisitionStop + kIntegerBytes,
  kEnd = kParamsLocked + kIntegerBytes,
};

constexpr std::size_t kAllRegisterBytes =
    static_cast<std::uint64_t>(Register::kEnd) - kFirstRegister;

constexpr std::size_t register_bytes(Register target) {
  return target < Register::kWidth ? kFloatBytes : kIntegerBytes;
}

// The features that decide what the images are and when they come. They stay
// as they are during an acquisition.
constexpr bool is_fixed_while_acquiring(Register target) {
  switch (target) {
    case Register::kAcquisitionFrameRate:
    case Register::kWidth:
    case Register::kHeight:
    case Register::kPixelFormat:
    case Register::kTestPattern:
    case Register::kAcquisitionMode:
      return true;
    default:
      return false;
  }
}

}  // namespace fault_lab
