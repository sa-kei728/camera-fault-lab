// Tests the settings file without GenTL.
#include "camera/settings.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "camera/limits.h"
#include "check.h"

using fault_lab::Camera;
using fault_lab::Fault;
using fault_lab::FaultKind;
using fault_lab::load_settings;
using fault_lab::Pace;
using fault_lab::parse_settings;
using fault_lab::Settings;
using fault_lab::SettingsError;

namespace {

Settings parse(const std::string& text) {
  return parse_settings(text, "folder/s.yaml");
}

// Whether the text is refused with this line and reason.
bool refused(const std::string& text, const std::string& line_and_reason) {
  try {
    parse(text);
  } catch (const SettingsError& error) {
    if (error.what() == "folder/s.yaml:" + line_and_reason) {
      return true;
    }
    std::fprintf(stderr, "another message: %s\n", error.what());
    return false;
  }
  std::fprintf(stderr, "not refused: %s\n", text.c_str());
  return false;
}

void test_without_settings() {
  for (const char* const text : {"", "# only a comment\n", "---\n", "{}"}) {
    const Settings settings = parse(text);
    CHECK(settings.pace == Pace::kRealtime);
    CHECK(settings.faults.empty());
    CHECK(settings.camera.width == 640);
    CHECK(settings.camera.height == 480);
    CHECK(settings.camera.frame_rate == 30);
    CHECK(settings.camera.test_pattern ==
          fault_lab::kTestPatternHorizontalRampMoving);
    CHECK(settings.log.empty());
  }
}

void test_all_settings() {
  const Settings settings = parse(R"(
camera: {width: 1280, height: 720, fps: 29.97, pattern: counter}
pace: wait
log: faults.jsonl
faults:
  - {frame: 120, kind: drop}
  - {frame: 200, kind: incomplete, filled: 0.5}
  - {frame: 300, kind: stall, ms: 1500}
  - {frame: 500, kind: disconnect, start: 1}
)");
  CHECK(settings.camera.width == 1280);
  CHECK(settings.camera.height == 720);
  CHECK(settings.camera.frame_rate == 29.97);
  CHECK(settings.camera.test_pattern == fault_lab::kTestPatternFrameCounter);
  CHECK(settings.pace == Pace::kWait);
  CHECK(settings.log == std::filesystem::path("folder/faults.jsonl"));
  CHECK(settings.faults.size() == 4);
  const Fault& drop = settings.faults[0];
  CHECK(drop.image == 120 && drop.kind == FaultKind::kDrop);
  CHECK(drop.only_start == 0);
  const Fault& incomplete = settings.faults[1];
  CHECK(incomplete.image == 200 && incomplete.kind == FaultKind::kIncomplete);
  CHECK(incomplete.filled == 0.5);
  const Fault& stall = settings.faults[2];
  CHECK(stall.image == 300 && stall.kind == FaultKind::kStall);
  CHECK(stall.stall_ms == 1500);
  const Fault& disconnect = settings.faults[3];
  CHECK(disconnect.image == 500 && disconnect.kind == FaultKind::kDisconnect);
  CHECK(disconnect.only_start == 1);
}

void test_the_camera_begins_with_the_settings() {
  const Camera camera(
      parse("camera: {width: 128, height: 66, fps: 5, pattern: line}").camera);
  CHECK(camera.width() == 128);
  CHECK(camera.height() == 66);
  CHECK(camera.time_of(1) == 200'000'000);
  // Only the picture with a line has the same brightness beside it.
  std::vector<std::uint8_t> image(camera.payload_size());
  camera.render(1, image.data());
  CHECK(image.at(100) == image.at(101));
}

void test_unknown_names() {
  CHECK(refused("pace: wait\nfault: []\n",
                "2: unknown name \"fault\" in the settings"));
  CHECK(refused("camera:\n  width: 640\n  gain: 1\n",
                "3: unknown name \"gain\" in camera"));
  CHECK(refused("faults:\n  - {frame: 1, kind: drop, stop: 1}\n",
                "2: unknown name \"stop\" in a failure"));
  CHECK(refused("[pace]: wait\n", "1: unknown name \"\" in the settings"));
}

void test_names_that_are_there_twice() {
  CHECK(refused("pace: wait\nlog: a\npace: wait\n", "3: pace is there twice"));
  CHECK(
      refused("camera: {width: 640, width: 640}\n", "1: width is there twice"));
  CHECK(refused("faults:\n  - frame: 1\n    kind: drop\n    frame: 2\n",
                "4: frame is there twice"));
}

void test_values_out_of_range() {
  const std::string width =
      "1: width has to be an integer from 64 to 4096 in steps of 8, not \"";
  // 0100 is 100, and not 64 as in YAML 1.1.
  for (const std::string text : {"56", "641", "4104", "0100", "64.0", "-64"}) {
    CHECK(refused("camera: {width: " + text + "}", width + text + "\""));
  }
  CHECK(refused("camera: {height: 481}",
                "1: height has to be an integer from 64 to 4096 in steps of 2, "
                "not \"481\""));
  for (const char* const value : {"0.5", "1001", ".nan", "nan", "fast"}) {
    CHECK(refused(std::string("camera: {fps: ") + value + "}",
                  std::string("1: fps has to be a number from 1 to 1000, "
                              "not \"") +
                      value + "\""));
  }
  CHECK(refused("camera: {pattern: ball}",
                "1: pattern has to be one of ramp, line, counter, not "
                "\"ball\""));
  CHECK(refused("\npace: slow",
                "2: pace has to be one of realtime, wait, not \"slow\""));
}

// The settings of one failure with these items.
std::string one_fault(const std::string& items) {
  return "faults:\n  - {" + items + "}\n";
}

void test_values_of_failures_out_of_range() {
  for (const char* const value : {"0", "-1", "1.5", "18446744073709551616"}) {
    const std::string reason =
        std::string(" has to be an integer of 1 or more, not \"") + value +
        "\"";
    CHECK(refused(one_fault(std::string("kind: drop, frame: ") + value),
                  "2: frame" + reason));
    CHECK(
        refused(one_fault(std::string("kind: drop, frame: 1, start: ") + value),
                "2: start" + reason));
  }
  CHECK(refused(one_fault("frame: 1, kind: lost"),
                "2: kind has to be one of drop, incomplete, stall, disconnect, "
                "not \"lost\""));
  for (const char* const value : {"1", "-0.1", "50%"}) {
    CHECK(refused(
        one_fault(std::string("frame: 1, kind: incomplete, filled: ") + value),
        std::string("2: filled has to be a number from 0 to less than 1, not "
                    "\"") +
            value + "\""));
  }
  for (const char* const value : {"0", "600001"}) {
    CHECK(refused(one_fault(std::string("frame: 1, kind: stall, ms: ") + value),
                  std::string("2: ms has to be an integer from 1 to 600000, "
                              "not \"") +
                      value + "\""));
  }
  const Settings limits = parse(
      "faults:\n"
      "  - {frame: 1, kind: incomplete, filled: 0}\n"
      "  - {frame: 2, kind: stall, ms: 1}\n"
      "  - {frame: 3, kind: stall, ms: 600000}\n");
  CHECK(limits.faults.size() == 3);
}

void test_items_that_do_not_fit_the_kind() {
  CHECK(refused(one_fault("kind: drop"), "2: the failure has no frame"));
  CHECK(refused(one_fault("frame: 1"), "2: the failure has no kind"));
  CHECK(refused(one_fault("frame: 1, kind: incomplete"),
                "2: the failure has no filled"));
  CHECK(
      refused(one_fault("frame: 1, kind: stall"), "2: the failure has no ms"));
  CHECK(refused(one_fault("frame: 1, kind: drop, ms: 5"),
                "2: ms does not belong to drop"));
  CHECK(refused(one_fault("frame: 1, kind: stall, ms: 5, filled: 0"),
                "2: filled does not belong to stall"));
}

// Two failures of image 7, each with more items or none.
std::string two_failures(const char* first, const char* second) {
  return std::string("faults:\n  - {frame: 7, kind: drop") + first +
         "}\n  - {frame: 7, kind: disconnect" + second + "}\n";
}

void test_two_failures_of_one_image() {
  const std::string refusal = "3: image 7 has two failures at the same start";
  CHECK(refused(two_failures("", ""), refusal));
  CHECK(refused(two_failures(", start: 1", ""), refusal));
  CHECK(refused(two_failures("", ", start: 2"), refusal));
  CHECK(refused(two_failures(", start: 2", ", start: 2"), refusal));
  CHECK(parse(two_failures(", start: 1", ", start: 2")).faults.size() == 2);
}

void test_values_of_another_form() {
  CHECK(refused("- pace\n", "1: the settings needs names with values"));
  CHECK(refused("pace: [wait]\n", "1: pace needs one value"));
  CHECK(refused("pace:\n", "1: pace needs one value"));
  CHECK(refused("camera: 640\n", "1: camera needs names with values"));
  CHECK(refused("pace: wait\nfaults:\n", "2: faults needs a list"));
  CHECK(refused("faults: {frame: 1, kind: drop}\n", "1: faults needs a list"));
  CHECK(refused("faults:\n  - drop\n", "2: a failure needs names with values"));
  CHECK(refused("log: \"\"\n", "1: log needs the path of a file"));
  CHECK(refused("log: ~\n", "1: log needs one value"));
  // A name in Shift_JIS.
  CHECK(refused("log: \x8B\x4C.jsonl\n", "1: log is not a path in UTF-8"));
  CHECK(refused("faults:\n  - {frame: 1, kind: drop}\n  -\n\npace: wait\n",
                "1: faults has nothing as its failure 2"));
  // This text is from yaml-cpp.
  CHECK(refused("pace: wait\ncamera: {width: 640\n",
                "3: end of map flow not found"));
}

// Nothing of the file may be ignored without a message.
void test_a_second_document() {
  const std::string refusal = "2: a second document begins";
  CHECK(refused("pace: wait\n---\npace: wait\n", refusal));
  CHECK(refused("---\n---\npace: wait\n", refusal));
  CHECK(refused("pace: wait\n---\n~\n---\nfaults: nonsense\n", refusal));
}

// The requirement CFG-04, and that a path begins in the folder of the file.
void test_paths() {
  const std::filesystem::path folder = std::filesystem::u8path(
      u8"settings test \u8a2d\u5b9a \u30ab\u30e1\u30e9");
  std::filesystem::create_directory(folder);
  const std::filesystem::path file =
      folder / std::filesystem::u8path(u8"\u5931\u6557.yaml");
  // Notepad may write a mark at the beginning, and ends lines in this way.
  std::ofstream(file, std::ios::binary)
      << "\xEF\xBB\xBFpace: wait\r\nlog: " << u8"\u8a18\u9332.jsonl" << "\r\n";
  const Settings settings = load_settings(file);
  CHECK(settings.pace == Pace::kWait);
  CHECK(settings.log_place == file.u8string() + ":2");
  CHECK(settings.log ==
        folder / std::filesystem::u8path(u8"\u8a18\u9332.jsonl"));
  const std::filesystem::path elsewhere = std::filesystem::absolute("a.jsonl");
  CHECK(parse("log: '" + elsewhere.u8string() + "'").log == elsewhere);

  const auto message = [](const std::filesystem::path& path) -> std::string {
    try {
      load_settings(path);
    } catch (const SettingsError& error) {
      return error.what();
    }
    return "";
  };
  // The log would delete the settings.
  std::ofstream(file, std::ios::binary) << "log: " << u8"\u5931\u6557.yaml";
  CHECK(message(file) ==
        file.u8string() + ":1: log is the settings file itself");
  CHECK(message(folder) ==
        folder.u8string() + ": cannot read the settings file");
  CHECK(message("missing.yaml") ==
        "missing.yaml: cannot read the settings file");
  std::filesystem::remove_all(folder);
}

}  // namespace

int main() {
  test_without_settings();
  test_all_settings();
  test_the_camera_begins_with_the_settings();
  test_unknown_names();
  test_names_that_are_there_twice();
  test_values_out_of_range();
  test_values_of_failures_out_of_range();
  test_items_that_do_not_fit_the_kind();
  test_two_failures_of_one_image();
  test_values_of_another_form();
  test_a_second_document();
  test_paths();
}
