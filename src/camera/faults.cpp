#include "camera/faults.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>

namespace fault_lab {
namespace {

// 0.29 of 100 bytes are 29, but the product of the two as double is a little
// less. This is more than such an error, and far less than a part of a byte
// that anybody would write into the settings.
constexpr double kRoundingError = 1e-6;

// The shortest text that gives the same number again. It does not depend on
// the language of the computer, as printf does.
std::string to_text(double value) {
  std::array<char, 32> text{};
  char* const begin = text.data();
  const auto result = std::to_chars(begin, begin + text.size(), value);
  return {begin, result.ptr};
}

}  // namespace

const char* name_of(FaultKind kind) {
  return std::find_if(kFaultKinds.begin(), kFaultKinds.end(),
                      [&](const auto& entry) { return entry.second == kind; })
      ->first;
}

const Fault* find_fault(const std::vector<Fault>& faults, std::uint64_t start,
                        std::uint64_t image) {
  const auto found =
      std::find_if(faults.begin(), faults.end(), [&](const Fault& fault) {
        return fault.image == image &&
               (fault.only_start == 0 || fault.only_start == start);
      });
  return found == faults.end() ? nullptr : &*found;
}

std::size_t filled_bytes(double filled, std::size_t image_bytes) {
  const double exact = filled * static_cast<double>(image_bytes);
  const auto bytes =
      static_cast<std::size_t>(std::floor(exact + kRoundingError));
  return std::min(bytes, image_bytes - 1);
}

std::string log_line(const Fault& fault, std::uint64_t start) {
  std::string line = R"({"format": )" + std::to_string(kLogFormat) +
                     R"(, "start": )" + std::to_string(start) +
                     R"(, "frame": )" + std::to_string(fault.image) +
                     R"(, "kind": ")" + name_of(fault.kind) + '"';
  if (fault.kind == FaultKind::kIncomplete) {
    line += R"(, "filled": )" + to_text(fault.filled);
  } else if (fault.kind == FaultKind::kStall) {
    line += R"(, "ms": )" + std::to_string(fault.stall_ms);
  }
  return line + "}";
}

}  // namespace fault_lab
