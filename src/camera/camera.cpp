#include "camera/camera.h"

#include <array>
#include <cstring>

#include "camera/description.h"
#include "camera/range.h"
#include "camera/registers.h"

namespace fault_lab {
namespace {

using RegisterBytes = std::array<std::uint8_t, kRegisterBytes>;

RegisterBytes to_little_endian(std::uint32_t value) {
  RegisterBytes bytes{};
  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes.at(i) = static_cast<std::uint8_t>(value >> (8 * i));
  }
  return bytes;
}

std::uint32_t from_little_endian(const void* data) {
  RegisterBytes bytes{};
  std::memcpy(bytes.data(), data, bytes.size());
  std::uint32_t value = 0;
  for (std::size_t i = 0; i < bytes.size(); ++i) {
    value |= static_cast<std::uint32_t>(bytes.at(i)) << (8 * i);
  }
  return value;
}

}  // namespace

Camera::Camera() : description_(make_description()) {}

Access Camera::read(std::uint64_t address, void* out, std::size_t size) const {
  if (is_inside(address, size, kDescriptionAddress, description_.size())) {
    std::memcpy(out, description_.data() + (address - kDescriptionAddress),
                size);
    return Access::kOk;
  }
  // In the order of the addresses. The two commands always read as 0.
  const std::array<std::uint32_t, kRegisterCount> values = {
      kWidth,
      kHeight,
      kPixelFormatMono8,
      kPayloadSize,
      kAcquisitionModeContinuous,
      0,
      0,
      params_locked_,
  };
  std::array<std::uint8_t, kRegisterCount * kRegisterBytes> bytes{};
  if (!is_inside(address, size, kFirstRegister, bytes.size())) {
    return Access::kInvalidAddress;
  }
  for (std::size_t i = 0; i < values.size(); ++i) {
    const RegisterBytes value = to_little_endian(values.at(i));
    std::memcpy(&bytes.at(i * kRegisterBytes), value.data(), value.size());
  }
  std::memcpy(out, bytes.data() + (address - kFirstRegister), size);
  return Access::kOk;
}

Access Camera::write(std::uint64_t address, const void* data,
                     std::size_t size) {
  // The range comes first: Register is too small for every address.
  if (size != kRegisterBytes || !is_inside(address, size, kFirstRegister,
                                           kRegisterCount * kRegisterBytes)) {
    return Access::kInvalidAddress;
  }
  switch (static_cast<Register>(address)) {
    case Register::kAcquisitionStart:
      acquiring_ = true;
      return Access::kOk;
    case Register::kAcquisitionStop:
      acquiring_ = false;
      return Access::kOk;
    case Register::kParamsLocked:
      params_locked_ = from_little_endian(data);
      return Access::kOk;
    case Register::kWidth:
    case Register::kHeight:
    case Register::kPixelFormat:
    case Register::kPayloadSize:
    case Register::kAcquisitionMode:
      return Access::kNotWritable;
    default:
      return Access::kInvalidAddress;
  }
}

void Camera::render(std::uint64_t number, std::uint8_t* out) {
  for (std::uint32_t y = 0; y < kHeight; ++y) {
    for (std::uint32_t x = 0; x < kWidth; ++x) {
      *out++ = static_cast<std::uint8_t>(x + number);
    }
  }
}

}  // namespace fault_lab
