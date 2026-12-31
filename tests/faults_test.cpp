// Tests the failures and their log without GenTL.
#include "camera/faults.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "camera/fault_log.h"
#include "check.h"

using fault_lab::Fault;
using fault_lab::FaultKind;
using fault_lab::FaultLog;
using fault_lab::filled_bytes;
using fault_lab::find_fault;
using fault_lab::log_line;

namespace {

// The images among the first 10 that fail after this start.
std::vector<std::uint64_t> failing_images(const std::vector<Fault>& faults,
                                          std::uint64_t start) {
  std::vector<std::uint64_t> images;
  for (std::uint64_t image = 1; image <= 10; ++image) {
    if (find_fault(faults, start, image) != nullptr) {
      images.push_back(image);
    }
  }
  return images;
}

void test_only_the_images_of_the_settings_fail() {
  using Images = std::vector<std::uint64_t>;
  const std::vector<Fault> faults = {{8, FaultKind::kDrop},
                                     {3, FaultKind::kIncomplete, 0.5, 0},
                                     {5, FaultKind::kDrop, 0, 2}};
  CHECK(failing_images({}, 1).empty());
  CHECK(failing_images(faults, 1) == Images({3, 8}));
  CHECK(failing_images(faults, 2) == Images({3, 5, 8}));
  CHECK(failing_images(faults, 3) == Images({3, 8}));
  CHECK(find_fault(faults, 1, 3)->kind == FaultKind::kIncomplete);
}

void test_each_start_can_have_its_own_failure() {
  const std::vector<Fault> faults = {{5, FaultKind::kDrop, 0, 1},
                                     {5, FaultKind::kIncomplete, 0.5, 2}};
  CHECK(find_fault(faults, 1, 5)->kind == FaultKind::kDrop);
  CHECK(find_fault(faults, 2, 5)->kind == FaultKind::kIncomplete);
  CHECK(find_fault(faults, 3, 5) == nullptr);
}

void test_filled_bytes() {
  CHECK(filled_bytes(0, 307200) == 0);
  CHECK(filled_bytes(0.5, 307200) == 153600);
  // The part of a byte does not count.
  CHECK(filled_bytes(0.5, 101) == 50);
  CHECK(filled_bytes(0.999, 100) == 99);
  // As double, 0.29 * 100 is less than 29.
  CHECK(filled_bytes(0.29, 100) == 29);
  // Something is always missing.
  CHECK(filled_bytes(0.999999999999, 307200) == 307199);
}

void test_lines_of_the_log() {
  CHECK(log_line({120, FaultKind::kDrop}, 1) ==
        R"({"format": 1, "start": 1, "frame": 120, "kind": "drop"})");
  CHECK(
      log_line({200, FaultKind::kIncomplete, 0.5, 2}, 2) ==
      R"({"format": 1, "start": 2, "frame": 200, "kind": "incomplete", "filled": 0.5})");
  CHECK(
      log_line({1, FaultKind::kIncomplete, 0, 0}, 3) ==
      R"({"format": 1, "start": 3, "frame": 1, "kind": "incomplete", "filled": 0})");
  CHECK(
      log_line({300, FaultKind::kStall, 0, 0, 1500}, 1) ==
      R"({"format": 1, "start": 1, "frame": 300, "kind": "stall", "ms": 1500})");
  CHECK(log_line({500, FaultKind::kDisconnect, 0, 1}, 1) ==
        R"({"format": 1, "start": 1, "frame": 500, "kind": "disconnect"})");
}

std::string content(const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(file), {}};
}

void test_the_log_is_a_file() {
  // In the folder where the test runs.
  const std::filesystem::path path =
      std::filesystem::u8path(u8"失敗 の記録.jsonl");
  FaultLog log;
  log.add("without a file, nothing happens");
  CHECK(log.open(path));
  log.add("first");
  // It is there while the camera still runs.
  CHECK(content(path) == "first\n");
  log.add("second");
  CHECK(content(path) == "first\nsecond\n");
  log.close();
  log.add("after the end, nothing happens");
  CHECK(content(path) == "first\nsecond\n");
  // An application may close the library and go on with it.
  CHECK(log.open(path));
  log.add("third");
  log.close();
  CHECK(content(path) == "first\nsecond\nthird\n");
  // Also when it had another file in between, or writes the path differently.
  const std::filesystem::path other = "other.jsonl";
  CHECK(log.open(other));
  CHECK(log.open("." / path));
  log.close();
  CHECK(content(path) == "first\nsecond\nthird\n");
  CHECK(std::filesystem::remove(other));
  // Nothing of an earlier run stays.
  FaultLog next_run;
  CHECK(next_run.open(path));
  CHECK(content(path).empty());
  next_run.close();
  CHECK(std::filesystem::remove(path));

  CHECK(!log.open(std::filesystem::u8path("no such folder/log.jsonl")));
  log.add("without a file, nothing happens");
}

}  // namespace

int main() {
  test_only_the_images_of_the_settings_fail();
  test_each_start_can_have_its_own_failure();
  test_filled_bytes();
  test_lines_of_the_log();
  test_the_log_is_a_file();
}
