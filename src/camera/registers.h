// The addresses of the registers. The camera and its description both use them.
// Each register is an unsigned integer of 4 bytes, little endian.
#pragma once

#include <cstddef>
#include <cstdint>

namespace fault_lab {

constexpr std::size_t kRegisterBytes = 4;
constexpr std::uint64_t kFirstRegister = 0x1000;

enum class Register : std::uint64_t {
  kWidth = kFirstRegister,
  kHeight = kWidth + kRegisterBytes,
  kPixelFormat = kHeight + kRegisterBytes,
  kPayloadSize = kPixelFormat + kRegisterBytes,
  kAcquisitionMode = kPayloadSize + kRegisterBytes,
  kAcquisitionStart = kAcquisitionMode + kRegisterBytes,
  kAcquisitionStop = kAcquisitionStart + kRegisterBytes,
  kParamsLocked = kAcquisitionStop + kRegisterBytes,
  kEnd = kParamsLocked + kRegisterBytes,
};

constexpr std::size_t kRegisterCount =
    (static_cast<std::uint64_t>(Register::kEnd) - kFirstRegister) /
    kRegisterBytes;

constexpr std::uint32_t kAcquisitionModeContinuous = 0;

}  // namespace fault_lab
