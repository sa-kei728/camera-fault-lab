// Keeps the producer in memory until the process ends, also when the
// application unloads it.
#pragma once

namespace fault_lab {

// Harvester unloads the file and loads it again to look for cameras. Without
// this, the starts would count from 1 again, and a failure of the first start
// would happen again after the application opened the camera again.
//
// This does nothing except on Windows. For Linux, CMakeLists.txt has an option
// of the linker.
void stay_loaded();

}  // namespace fault_lab
