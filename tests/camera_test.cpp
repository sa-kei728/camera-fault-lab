// Tests the camera without GenTL.
#include "camera/camera.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include "check.h"

using fault_lab::Access;
using fault_lab::Camera;
using fault_lab::kFloatBytes;
using fault_lab::kIntegerBytes;
using fault_lab::Register;

namespace {

std::uint64_t address(Register target) {
  return static_cast<std::uint64_t>(target);
}

// The bytes are put together here, so that the byte order is tested too.
std::uint64_t read_bits(const Camera& camera, Register source,
                        std::size_t size) {
  std::uint8_t bytes[kFloatBytes] = {};
  CHECK(camera.read(address(source), bytes, size) == Access::kOk);
  std::uint64_t value = 0;
  for (std::size_t i = 0; i < size; ++i) {
    value |= static_cast<std::uint64_t>(bytes[i]) << (8 * i);
  }
  return value;
}

Access write_bits(Camera& camera, Register target, std::uint64_t bits,
                  std::size_t size) {
  std::uint8_t bytes[kFloatBytes] = {};
  for (std::size_t i = 0; i < size; ++i) {
    bytes[i] = static_cast<std::uint8_t>(bits >> (8 * i));
  }
  return camera.write(address(target), bytes, size);
}

std::uint64_t read(const Camera& camera, Register source) {
  return read_bits(camera, source, kIntegerBytes);
}

Access write(Camera& camera, Register target, std::uint32_t value) {
  return write_bits(camera, target, value, kIntegerBytes);
}

double read_float(const Camera& camera, Register source) {
  const std::uint64_t bits = read_bits(camera, source, kFloatBytes);
  double value = 0;
  std::memcpy(&value, &bits, sizeof value);
  return value;
}

Access write_float(Camera& camera, Register target, double value) {
  std::uint64_t bits = 0;
  std::memcpy(&bits, &value, sizeof bits);
  return write_bits(camera, target, bits, kFloatBytes);
}

std::vector<std::uint8_t> image_of(const Camera& camera, std::uint64_t number) {
  std::vector<std::uint8_t> image(camera.payload_size());
  camera.render(number, image.data());
  return image;
}

void test_first_values() {
  const Camera camera;
  CHECK(read(camera, Register::kWidth) == 640);
  CHECK(read(camera, Register::kHeight) == 480);
  CHECK(read(camera, Register::kPixelFormat) == 0x01080001);
  CHECK(read(camera, Register::kPayloadSize) == std::uint64_t{640} * 480);
  CHECK(read(camera, Register::kParamsLocked) == 0);
  CHECK(read_float(camera, Register::kAcquisitionFrameRate) == 30);
  CHECK(read_float(camera, Register::kExposureTime) == 10'000);
}

// Tries a value that is accepted, and one that is refused and changes nothing.
void check_limit(Register target, std::uint32_t good, std::uint32_t bad) {
  Camera camera;
  CHECK(write(camera, target, good) == Access::kOk);
  CHECK(write(camera, target, bad) == Access::kInvalidValue);
  CHECK(read(camera, target) == good);
}

void check_limit(Register target, double good, double bad) {
  Camera camera;
  CHECK(write_float(camera, target, good) == Access::kOk);
  CHECK(write_float(camera, target, bad) == Access::kInvalidValue);
  CHECK(read_float(camera, target) == good);
}

void test_limits() {
  check_limit(Register::kWidth, 64U, 56U);
  check_limit(Register::kWidth, 4096U, 4104U);
  check_limit(Register::kWidth, 72U, 73U);
  check_limit(Register::kWidth, 72U, 68U);
  check_limit(Register::kWidth, 64U, 0U);
  check_limit(Register::kWidth, 64U, 0xFFFFFFF8U);
  check_limit(Register::kHeight, 64U, 62U);
  check_limit(Register::kHeight, 4096U, 4098U);
  check_limit(Register::kHeight, 66U, 67U);
  check_limit(Register::kParamsLocked, 1U, 2U);
  check_limit(Register::kPixelFormat, 0x01080001U, 0x01100003U);
  check_limit(Register::kTestPattern, 0U, 3U);
  check_limit(Register::kTestPattern, 1U, 3U);
  check_limit(Register::kTestPattern, 2U, 0xFFFFFFFFU);
  check_limit(Register::kAcquisitionMode, 0U, 1U);

  constexpr double kNan = std::numeric_limits<double>::quiet_NaN();
  constexpr double kInfinity = std::numeric_limits<double>::infinity();
  check_limit(Register::kExposureTime, 1.0, 0.999);
  check_limit(Register::kExposureTime, 1e6, 1000000.1);
  check_limit(Register::kExposureTime, 0.1 + 33.3, kNan);
  check_limit(Register::kAcquisitionFrameRate, 1.0, 0.999);
  check_limit(Register::kAcquisitionFrameRate, 1000.0, 1000.1);
  check_limit(Register::kAcquisitionFrameRate, 29.97, -29.97);
  check_limit(Register::kAcquisitionFrameRate, 29.97, kInfinity);
}

void test_payload_size() {
  Camera camera;
  CHECK(write(camera, Register::kPayloadSize, 1) == Access::kNotWritable);
  CHECK(write(camera, Register::kWidth, 4096) == Access::kOk);
  CHECK(write(camera, Register::kHeight, 4096) == Access::kOk);
  CHECK(read(camera, Register::kPayloadSize) == std::uint64_t{4096} * 4096);
  CHECK(camera.payload_size() == 4096 * 4096);
}

void check_fixed(Camera& camera, Access expected) {
  CHECK(write(camera, Register::kWidth, 64) == expected);
  CHECK(write(camera, Register::kHeight, 64) == expected);
  CHECK(write(camera, Register::kPixelFormat, 0x01080001) == expected);
  CHECK(write(camera, Register::kTestPattern, 0) == expected);
  CHECK(write(camera, Register::kAcquisitionMode, 0) == expected);
  CHECK(write_float(camera, Register::kAcquisitionFrameRate, 60) == expected);
  // The exposure time changes nothing, so it can always change.
  CHECK(write_float(camera, Register::kExposureTime, 20) == Access::kOk);
}

void test_changes_during_an_acquisition() {
  Camera camera;
  // Each of the three is enough by itself.
  CHECK(write(camera, Register::kAcquisitionStart, 1) == Access::kOk);
  check_fixed(camera, Access::kLocked);
  CHECK(read(camera, Register::kWidth) == 640);
  CHECK(write(camera, Register::kAcquisitionStop, 1) == Access::kOk);

  CHECK(write(camera, Register::kParamsLocked, 1) == Access::kOk);
  check_fixed(camera, Access::kLocked);
  CHECK(write(camera, Register::kParamsLocked, 0) == Access::kOk);

  camera.set_streaming(true);
  check_fixed(camera, Access::kLocked);
  camera.set_streaming(false);

  check_fixed(camera, Access::kOk);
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
  std::uint8_t bytes[2 * kIntegerBytes] = {};
  const std::uint64_t last = address(Register::kEnd) - kIntegerBytes;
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
  CHECK(camera.write(far, bytes, kIntegerBytes) == Access::kInvalidAddress);
}

void test_writes_that_are_not_one_register() {
  Camera camera;
  const std::uint8_t bytes[2 * kFloatBytes] = {};
  const std::uint64_t exposure = address(Register::kExposureTime);
  const std::uint64_t width = address(Register::kWidth);
  // Half of a float, the middle of two, and two at once.
  CHECK(camera.write(exposure, bytes, 4) == Access::kInvalidAddress);
  CHECK(camera.write(exposure + 4, bytes, 8) == Access::kInvalidAddress);
  CHECK(camera.write(exposure, bytes, 16) == Access::kInvalidAddress);
  CHECK(camera.write(width, bytes, 8) == Access::kInvalidAddress);
  CHECK(camera.write(width + 2, bytes, 4) == Access::kInvalidAddress);
  CHECK(read(camera, Register::kWidth) == 640);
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

void test_ramp() {
  constexpr std::uint8_t kGuard = 0xA5;
  Camera camera;
  CHECK(write(camera, Register::kWidth, 320) == Access::kOk);
  CHECK(write(camera, Register::kHeight, 64) == Access::kOk);
  std::vector<std::uint8_t> image(camera.payload_size() + 1, kGuard);
  camera.render(1, image.data());
  CHECK(image.at(0) == 1);
  CHECK(image.at(319) == (319 + 1) % 256);
  CHECK(image.at(320) == 1);  // all rows are the same
  CHECK(image.at(320 * 64 - 1) == (319 + 1) % 256);
  CHECK(image.back() == kGuard);
  CHECK(image_of(camera, 257) == image_of(camera, 1));
  CHECK(image_of(camera, std::uint64_t{0x100000002}).at(0) == 2);
}

Camera small_camera(std::uint32_t pattern) {
  Camera camera;
  CHECK(write(camera, Register::kWidth, 64) == Access::kOk);
  CHECK(write(camera, Register::kHeight, 64) == Access::kOk);
  CHECK(write(camera, Register::kTestPattern, pattern) == Access::kOk);
  return camera;
}

void test_line() {
  const Camera camera = small_camera(1);
  // After the last column, it starts again on the left.
  for (const std::uint64_t number : {1U, 63U, 64U, 65U}) {
    const std::vector<std::uint8_t> image = image_of(camera, number);
    for (std::size_t i = 0; i < image.size(); ++i) {
      CHECK(image[i] == (i % 64 == number % 64 ? 255 : 0));
    }
  }
}

// The box with the digits, one character for each cell. Each cell has to have
// one color, and around the box there has to be the gradient.
std::string box_of(const Camera& camera, std::uint64_t number,
                   std::size_t columns, std::size_t scale) {
  constexpr std::size_t kRows = 9;
  const std::vector<std::uint8_t> image = image_of(camera, number);
  const std::size_t width = camera.width();
  const std::size_t left = (width - columns * scale) / 2;
  const std::size_t top = (camera.height() - kRows * scale) / 2;
  std::string cells(columns * kRows, '?');
  for (std::size_t i = 0; i < image.size(); ++i) {
    const std::size_t x = i % width;
    const std::size_t y = i / width;
    if (x < left || x >= left + columns * scale || y < top ||
        y >= top + kRows * scale) {
      CHECK(image[i] == (x + number) % 256);
      continue;
    }
    CHECK(image[i] == 0 || image[i] == 255);
    const char color = image[i] == 0 ? '.' : '#';
    char& cell = cells.at((y - top) / scale * columns + (x - left) / scale);
    CHECK(cell == '?' || cell == color);
    cell = color;
  }
  return cells;
}

void test_counter() {
  Camera camera;
  CHECK(write(camera, Register::kTestPattern, 2) == Access::kOk);
  // 37 columns fit 17 times into 640 pixels.
  CHECK(box_of(camera, 12'345, 37, 17) ==
        "....................................."
        "..###....#....###..#####....#..#####."
        ".#...#..##...#...#....#....##..#....."
        ".#..##...#.......#...#....#.#..####.."
        ".#.#.#...#......#.....#..#..#......#."
        ".##..#...#.....#.......#.#####.....#."
        ".#...#...#....#....#...#....#..#...#."
        "..###...###..#####..###.....#...###.."
        ".....................................");
}

void test_counter_on_a_small_image() {
  const Camera camera = small_camera(2);
  // The other digits, and one more digit than usual.
  CHECK(box_of(camera, 1'067'890, 43, 1) ==
        "..........................................."
        "...#....###....##..#####..###...###...###.."
        "..##...#...#..#........#.#...#.#...#.#...#."
        "...#...#..##.#........#..#...#.#...#.#..##."
        "...#...#.#.#.####....#....###...####.#.#.#."
        "...#...##..#.#...#..#....#...#.....#.##..#."
        "...#...#...#.#...#..#....#...#....#..#...#."
        "..###...###...###...#.....###...##....###.."
        "...........................................");
  // Ten digits fit, so the first two of twelve are left out.
  CHECK(box_of(camera, 991'234'567'890, 61, 1) ==
        box_of(camera, 1'234'567'890, 61, 1));
}

void test_times() {
  Camera camera;
  CHECK(camera.time_of(0) == 0);
  CHECK(camera.time_of(1) == 33'333'333);
  CHECK(camera.time_of(2) == 66'666'667);
  CHECK(camera.time_of(3) == 100'000'000);
  CHECK(write_float(camera, Register::kExposureTime, 1e6) == Access::kOk);
  CHECK(camera.time_of(3) == 100'000'000);
  CHECK(write_float(camera, Register::kAcquisitionFrameRate, 1000) ==
        Access::kOk);
  CHECK(camera.time_of(1) == 1'000'000);
}

void test_exposure_time_does_not_change_the_image() {
  Camera camera;
  const std::vector<std::uint8_t> before = image_of(camera, 1);
  CHECK(write_float(camera, Register::kExposureTime, 1e6) == Access::kOk);
  CHECK(image_of(camera, 1) == before);
}

}  // namespace

int main() {
  test_first_values();
  test_limits();
  test_payload_size();
  test_changes_during_an_acquisition();
  test_acquisition_commands();
  test_addresses_outside();
  test_writes_that_are_not_one_register();
  test_description();
  test_ramp();
  test_line();
  test_counter();
  test_counter_on_a_small_image();
  test_times();
  test_exposure_time_does_not_change_the_image();
}
