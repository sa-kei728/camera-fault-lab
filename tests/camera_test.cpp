// Tests the camera without GenTL.
#include "camera/camera.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "camera/registers.h"
#include "check.h"

using fault_lab::Access;
using fault_lab::Camera;
using fault_lab::kRegisterBytes;
using fault_lab::Register;

namespace {

std::uint64_t address(Register target) {
  return static_cast<std::uint64_t>(target);
}

// The bytes are put together here, so that the byte order is tested too.
std::uint32_t read(const Camera& camera, Register source) {
  std::uint8_t bytes[kRegisterBytes] = {};
  CHECK(camera.read(address(source), bytes, sizeof bytes) == Access::kOk);
  std::uint32_t value = 0;
  for (std::size_t i = 0; i < kRegisterBytes; ++i) {
    value |= static_cast<std::uint32_t>(bytes[i]) << (8 * i);
  }
  return value;
}

Access write(Camera& camera, Register target, std::uint8_t value) {
  const std::uint8_t bytes[kRegisterBytes] = {value};
  return camera.write(address(target), bytes, sizeof bytes);
}

void test_registers() {
  Camera camera;
  CHECK(read(camera, Register::kWidth) == 320);
  CHECK(read(camera, Register::kHeight) == 240);
  CHECK(read(camera, Register::kPixelFormat) == 0x01080001);
  CHECK(read(camera, Register::kPayloadSize) == 320 * 240);
  CHECK(write(camera, Register::kWidth, 1) == Access::kNotWritable);
  CHECK(write(camera, Register::kParamsLocked, 1) == Access::kOk);
  CHECK(read(camera, Register::kParamsLocked) == 1);
}

void test_acquisition_commands() {
  Camera camera;
  CHECK(!camera.acquiring());
  CHECK(write(camera, Register::kAcquisitionStart, 1) == Access::kOk);
  CHECK(camera.acquiring());
  CHECK(write(camera, Register::kAcquisitionStop, 1) == Access::kOk);
  CHECK(!camera.acquiring());
}

void test_addresses_outside() {
  Camera camera;
  std::uint8_t bytes[2 * kRegisterBytes] = {};
  const std::uint64_t last = address(Register::kEnd) - kRegisterBytes;
  CHECK(camera.read(last, bytes, sizeof bytes) == Access::kInvalidAddress);
  CHECK(camera.read(address(Register::kEnd), bytes, 0) == Access::kOk);
  CHECK(camera.read(0, bytes, 1) == Access::kInvalidAddress);
  CHECK(camera.read(std::numeric_limits<std::uint64_t>::max(), bytes, 1) ==
        Access::kInvalidAddress);
  CHECK(camera.read(address(Register::kWidth), bytes,
                    std::numeric_limits<std::size_t>::max()) ==
        Access::kInvalidAddress);
  CHECK(write(camera, Register::kEnd, 1) == Access::kInvalidAddress);
  CHECK(camera.write(last, bytes, 1) == Access::kInvalidAddress);
  // The low bits are those of a register, so a cut address would reach it.
  const std::uint64_t far = std::uint64_t{0x10000} + last;
  CHECK(camera.write(far, bytes, kRegisterBytes) == Access::kInvalidAddress);
}

void test_description() {
  const Camera camera;
  const std::string& expected = camera.description();
  std::string text(expected.size(), '\0');
  CHECK(camera.read(fault_lab::kDescriptionAddress, text.data(), text.size()) ==
        Access::kOk);
  CHECK(text == expected);
  CHECK(text.find("<?xml") == 0);
  CHECK(camera.read(fault_lab::kDescriptionAddress + 1, text.data(),
                    text.size()) == Access::kInvalidAddress);
}

void test_image() {
  constexpr std::uint8_t kGuard = 0xA5;
  std::vector<std::uint8_t> image(fault_lab::kPayloadSize + 1, kGuard);
  Camera::render(1, image.data());
  CHECK(image.at(0) == 1);
  CHECK(image.at(319) == (319 + 1) % 256);
  CHECK(image.at(320) == 1);  // all rows are the same
  CHECK(image.at(fault_lab::kPayloadSize - 1) == (319 + 1) % 256);
  Camera::render(257, image.data());  // the same image again
  CHECK(image.at(0) == 1);
  Camera::render(std::uint64_t{0x100000002}, image.data());
  CHECK(image.at(0) == 2);
  CHECK(image.back() == kGuard);
}

}  // namespace

int main() {
  test_registers();
  test_acquisition_commands();
  test_addresses_outside();
  test_description();
  test_image();
}
