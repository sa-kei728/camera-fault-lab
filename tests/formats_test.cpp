// Tests that this version reads the settings files of the released versions
// with the same meaning, and that the log still has the lines that they wrote.
// docs/interfaces/settings.md says what is covered.
//
// Do not change the samples in tests/formats/. When a release has new items,
// add a folder with the name of its version.
#include <cstddef>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

#include "camera/faults.h"
#include "camera/limits.h"
#include "camera/settings.h"
#include "camera/video.h"
#include "check.h"

using fault_lab::Fault;
using fault_lab::FaultKind;
using fault_lab::load_settings;
using fault_lab::log_line;
using fault_lab::Pace;
using fault_lab::Settings;

namespace {

bool same(const Fault& a, const Fault& b) {
  return a.image == b.image && a.kind == b.kind && a.filled == b.filled &&
         a.only_start == b.only_start && a.stall_ms == b.stall_ms;
}

bool same(const std::vector<Fault>& a, const std::vector<Fault>& b) {
  if (a.size() != b.size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (!same(a[i], b[i])) {
      return false;
    }
  }
  return true;
}

// Reads the next line of a sample, without the end that Git adds on Windows.
std::string next_line(std::ifstream& log) {
  std::string line;
  CHECK(std::getline(log, line));
  if (!line.empty() && line.back() == '\r') {
    line.pop_back();
  }
  return line;
}

void test_all_items_of_v0_1_0(const std::filesystem::path& folder) {
  const Settings settings = load_settings(folder / "all.yaml");
  CHECK(settings.camera.width == 1280);
  CHECK(settings.camera.height == 720);
  CHECK(settings.camera.frame_rate == 29.97);
  CHECK(settings.camera.test_pattern == fault_lab::kTestPatternFrameCounter);
  CHECK(settings.pace == Pace::kWait);
  CHECK(settings.log == folder / "faults.jsonl");
  CHECK(same(settings.faults, {{120, FaultKind::kDrop},
                               {200, FaultKind::kIncomplete, 0.5},
                               {300, FaultKind::kStall, 0, 0, 1500},
                               {500, FaultKind::kDisconnect, 0, 1}}));

  std::ifstream log(folder / "faults.jsonl");
  for (const Fault& fault : settings.faults) {
    // Only the number of the format is new, and a line without it means 1.
    CHECK(log_line(fault, 1) == R"({"format": 1, )" + next_line(log).substr(1));
  }
  std::string rest;
  CHECK(!std::getline(log, rest));
}

void test_the_new_items_of_v0_2_0(const std::filesystem::path& folder) {
  const Settings settings = load_settings(folder / "video.yaml");
  CHECK(settings.camera.video != nullptr);
  CHECK(settings.camera.video->count() == 2);
  CHECK(settings.camera.width == 64);
  CHECK(settings.camera.height == 64);
  CHECK(settings.camera.frame_rate == 30);  // the settings, not the video
  CHECK(settings.camera.test_pattern == fault_lab::kTestPatternOff);
  CHECK(settings.log == folder / "faults.jsonl");

  std::ifstream log(folder / "faults.jsonl");
  for (const Fault& fault : settings.faults) {
    CHECK(log_line(fault, 1) == next_line(log));
  }
  std::string rest;
  CHECK(!std::getline(log, rest));
}

void test_the_other_values_of_v0_1_0(const std::filesystem::path& folder) {
  const Settings line = load_settings(folder / "line.yaml");
  CHECK(line.camera.test_pattern == fault_lab::kTestPatternVerticalLineMoving);
  CHECK(line.pace == Pace::kRealtime);
  CHECK(line.log.empty());
  CHECK(same(line.faults,
             {{10, FaultKind::kDrop, 0, 1}, {10, FaultKind::kStall, 0, 2, 1}}));

  const Settings ramp = load_settings(folder / "ramp.yaml");
  CHECK(ramp.camera.test_pattern ==
        fault_lab::kTestPatternHorizontalRampMoving);
  // What a file does not say keeps its value, too.
  CHECK(ramp.camera.width == 640);
  CHECK(ramp.camera.height == 480);
  CHECK(ramp.camera.frame_rate == 30);
  CHECK(ramp.pace == Pace::kRealtime);
  CHECK(ramp.log.empty());
  CHECK(ramp.faults.empty());
}

// So that nobody adds a sample that no test reads.
void test_that_every_sample_is_read(const std::filesystem::path& formats) {
  std::set<std::string> files;
  for (const auto& entry :
       std::filesystem::recursive_directory_iterator(formats)) {
    if (entry.is_regular_file()) {
      files.insert(entry.path().lexically_relative(formats).generic_string());
    }
  }
  CHECK(
      (files == std::set<std::string>{"v0.1.0/all.yaml", "v0.1.0/faults.jsonl",
                                      "v0.1.0/line.yaml", "v0.1.0/ramp.yaml",
                                      "v0.2.0/faults.jsonl", "v0.2.0/parts.y4m",
                                      "v0.2.0/video.yaml"}));
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 2) {
    std::fprintf(stderr, "usage: formats_test <the folder tests/formats>\n");
    return 2;
  }
  try {
    const std::filesystem::path formats = argv[1];
    test_all_items_of_v0_1_0(formats / "v0.1.0");
    test_the_other_values_of_v0_1_0(formats / "v0.1.0");
    test_the_new_items_of_v0_2_0(formats / "v0.2.0");
    test_that_every_sample_is_read(formats);
  } catch (const std::exception& error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
  }
}
