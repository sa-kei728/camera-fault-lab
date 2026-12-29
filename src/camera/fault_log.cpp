#include "camera/fault_log.h"

#include <iostream>

namespace fault_lab {

bool FaultLog::open(const std::filesystem::path& path) {
  close();
  // In binary, so that the lines end in the same way on every system.
  file_.open(path, std::ios::binary |
                       (path == path_ ? std::ios::app : std::ios::trunc));
  if (file_.is_open()) {
    path_ = path;
  }
  return file_.is_open();
}

void FaultLog::close() {
  file_.close();
  file_.clear();
}

void FaultLog::add(const std::string& line) {
  if (!file_.is_open()) {
    return;
  }
  file_ << line << '\n' << std::flush;
  if (!file_) {
    // The images go on. An error of the log is not a failure of the camera.
    std::cerr << "camera-fault-lab: cannot write to the log\n";
    close();
  }
}

}  // namespace fault_lab
