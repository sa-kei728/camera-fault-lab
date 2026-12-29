// The settings file: which failures happen, and how the camera begins.
// docs/interfaces/settings.md describes it for users.
#pragma once

#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#include "camera/camera.h"
#include "camera/faults.h"

namespace fault_lab {

// The environment variable with the path of the settings file.
constexpr const char* kSettingsVariable = "CAMERA_FAULT_CONFIG";

// What decides when the camera makes an image.
enum class Pace : std::uint8_t {
  kRealtime,  // the frame rate, also when no buffer is free
  kWait,      // the application: an image is made when it asks for one
};

// These are the settings without a file, too.
struct Settings {
  Pace pace = Pace::kRealtime;
  std::vector<Fault> faults{};
  CameraSettings camera{};
  std::filesystem::path log{};  // empty: no log
  std::string log_place{};      // the file and the line that name the log
};

// A mistake in the settings. The text says the file, the line, and the reason.
class SettingsError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

// The settings in this text. The messages name the file, and a relative path
// in the text begins in its folder.
Settings parse_settings(const std::string& text,
                        const std::filesystem::path& file);

Settings load_settings(const std::filesystem::path& file);

// The settings from the file that the environment variable names.
Settings settings_from_environment();

}  // namespace fault_lab
