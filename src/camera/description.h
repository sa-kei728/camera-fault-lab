#pragma once

#include <string>

#include "camera/limits.h"

namespace fault_lab {

// The XML that tells applications which features the camera has, and in which
// registers they are. The rest is the same for every camera.
std::string make_description(const IntegerRange& width,
                             const IntegerRange& height, bool has_video);

}  // namespace fault_lab
