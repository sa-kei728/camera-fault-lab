// The failures that the settings ask for, and what they do to an image.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace fault_lab {

enum class FaultKind : std::uint8_t {
  kDrop,        // the image is made, but never arrives
  kIncomplete,  // only the first part of the image arrives
  kStall,       // for some time, the camera makes no images
  kDisconnect,  // instead of the image, the camera does not answer any more
};

// The names in the settings and in the log.
constexpr std::array<std::pair<const char*, FaultKind>, 4> kFaultKinds = {
    {{"drop", FaultKind::kDrop},
     {"incomplete", FaultKind::kIncomplete},
     {"stall", FaultKind::kStall},
     {"disconnect", FaultKind::kDisconnect}}};
const char* name_of(FaultKind kind);

struct Fault {
  std::uint64_t image = 0;
  FaultKind kind = FaultKind::kDrop;
  double filled = 0;             // only for kIncomplete: 0 or more, less than 1
  std::uint64_t only_start = 0;  // 0: at each start of the acquisition
  std::uint64_t stall_ms = 0;    // only for kStall: more than 0
};

// The failure of this image after this start of the acquisition, or nullptr.
// Both count from 1.
const Fault* find_fault(const std::vector<Fault>& faults, std::uint64_t start,
                        std::uint64_t image);

// The bytes that arrive, without the part of a byte. Always less than the
// whole image.
std::size_t filled_bytes(double filled, std::size_t image_bytes);

// The number of the format of the log. A new number says that a program for the
// old one would misread a line. A line with one more name keeps the number.
inline constexpr int kLogFormat = 1;

// The line of the log for a failure that happened, as JSON.
std::string log_line(const Fault& fault, std::uint64_t start);

}  // namespace fault_lab
