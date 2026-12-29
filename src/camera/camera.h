// The camera itself: its registers, its description, and its images.
// Nothing here knows GenTL, so this part can be tested without it.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace fault_lab {

constexpr std::uint32_t kWidth = 320;
constexpr std::uint32_t kHeight = 240;
constexpr std::uint32_t kPayloadSize = kWidth * kHeight;  // Mono8: a byte each
constexpr std::uint32_t kPixelFormatMono8 = 0x01080001;

// The one failure so far: this image is made, but never arrives. It is fixed
// here until there is a settings file.
constexpr std::uint64_t kDroppedImage = 10;

// The description allows only letters, digits, and _ in these two names.
constexpr const char* kVendor = "CameraFaultLab";
constexpr const char* kModel = "FaultLabCamera";
constexpr const char* kSerialNumber = "0";
constexpr const char* kCameraVersion = "0.1.0";

// The name of the port in the description.
constexpr const char* kPortName = "Device";

constexpr std::uint64_t kDescriptionAddress = 0x10000;
constexpr const char* kDescriptionFileName = "camera_fault_lab.xml";

enum class Access : std::uint8_t { kOk, kInvalidAddress, kNotWritable };

class Camera {
 public:
  Camera();

  // Both need the whole range to be inside of the registers or, for reading,
  // of the description. A write covers exactly one register.
  Access read(std::uint64_t address, void* out, std::size_t size) const;
  Access write(std::uint64_t address, const void* data, std::size_t size);

  // True between the commands AcquisitionStart and AcquisitionStop.
  bool acquiring() const { return acquiring_; }

  // Writes kPayloadSize bytes: a gradient that moves by one pixel per image.
  static void render(std::uint64_t number, std::uint8_t* out);

  const std::string& description() const { return description_; }

 private:
  std::string description_;
  std::uint32_t params_locked_ = 0;
  bool acquiring_ = false;
};

}  // namespace fault_lab
