// The camera itself: its registers, its description, and its images.
// Nothing here knows GenTL, so this part can be tested without it.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include "camera/limits.h"
#include "camera/registers.h"
#include "camera/video.h"

namespace fault_lab {

// The description allows only letters, digits, and _ in these two names.
constexpr const char* kVendor = "CameraFaultLab";
constexpr const char* kModel = "FaultLabCamera";
constexpr const char* kSerialNumber = "0";
constexpr const char* kCameraVersion = "0.1.0";

// The name of the port in the description.
constexpr const char* kPortName = "Device";

constexpr std::uint64_t kDescriptionAddress = 0x10000;
constexpr const char* kDescriptionFileName = "camera_fault_lab.xml";

enum class Access : std::uint8_t {
  kOk,
  kInvalidAddress,
  kNotWritable,
  kInvalidValue,
  kLocked,  // the feature cannot change during an acquisition
};

// The values of the features when the camera is opened.
struct CameraSettings {
  std::uint32_t width = 640;
  std::uint32_t height = 480;
  double frame_rate = 30;
  std::uint32_t test_pattern = kTestPatternHorizontalRampMoving;
  // Without one, the camera draws the test pattern. With one, the size is that
  // of the video, and cannot change.
  std::shared_ptr<Video> video{};
};

class Camera {
 public:
  explicit Camera(const CameraSettings& settings = {});

  // Both need the whole range to be inside of the registers or, for reading,
  // of the description. A write covers exactly one register.
  Access read(std::uint64_t address, void* out, std::size_t size) const;
  Access write(std::uint64_t address, const void* data, std::size_t size);

  // True between the commands AcquisitionStart and AcquisitionStop.
  bool acquiring() const { return acquiring_; }

  // Tells the camera that somebody has prepared buffers for images of the
  // present size. Until this ends, the size stays as it is.
  void set_streaming(bool streaming) { streaming_ = streaming; }

  std::uint32_t width() const { return width_; }
  std::uint32_t height() const { return height_; }
  // The bytes of an image. Mono8 has one for each pixel.
  std::uint32_t payload_size() const { return width_ * height_; }

  // The nanoseconds from the start of the acquisition to the image with this
  // number, when nothing holds the camera up.
  std::uint64_t time_of(std::uint64_t number) const;

  // Writes payload_size() bytes: the image of the video, which begins again
  // after its end, or the one that TestPattern asks for. Numbers begin at 1.
  void render(std::uint64_t number, std::uint8_t* out) const;

  const std::string& description() const { return description_; }

 private:
  Access write_float(Register target, double value);
  Access write_integer(Register target, std::uint32_t value);
  bool is_locked(Register target) const;

  std::shared_ptr<Video> video_;
  IntegerRange width_range_;
  IntegerRange height_range_;
  std::string description_;
  double exposure_time_ = 10'000;
  double frame_rate_;
  std::uint32_t width_;
  std::uint32_t height_;
  std::uint32_t test_pattern_;
  std::uint32_t params_locked_ = 0;
  bool acquiring_ = false;
  bool streaming_ = false;
};

}  // namespace fault_lab
