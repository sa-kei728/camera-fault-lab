// The file that says which failures happened: one line of JSON for each.
#pragma once

#include <filesystem>
#include <fstream>
#include <set>
#include <string>

namespace fault_lab {

class FaultLog {
 public:
  // Begins an empty file, or goes on with one that this log began before. False
  // when that is not possible.
  bool open(const std::filesystem::path& path);
  void close();

  // Does nothing without a file. Each line is in the file at once, so that it
  // is there when the application crashes on the failure.
  void add(const std::string& line);

 private:
  std::set<std::filesystem::path> begun_;
  std::ofstream file_;
};

}  // namespace fault_lab
