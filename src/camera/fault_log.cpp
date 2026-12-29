#include "camera/fault_log.h"

#include <iostream>
#include <system_error>

namespace fault_lab {

bool FaultLog::open(const std::filesystem::path& path) {
  close();
  // In binary, so that the lines end in the same way on every system.
  file_.open(path, std::ios::binary | std::ios::app);
  if (!file_.is_open()) {
    return false;
  }
  // The file exists now, so each way to write its path leads to the same one.
  std::error_code ignored;
  if (begun_.insert(std::filesystem::canonical(path, ignored)).second) {
    file_.close();
    file_.open(path, std::ios::binary | std::ios::trunc);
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
