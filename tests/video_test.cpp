// Tests the video without GenTL: the file, the settings, and the camera.
#include "camera/video.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include "camera/camera.h"
#include "camera/limits.h"
#include "camera/registers.h"
#include "camera/settings.h"
#include "check.h"

using fault_lab::Access;
using fault_lab::Camera;
using fault_lab::parse_settings;
using fault_lab::Register;
using fault_lab::Settings;
using fault_lab::SettingsError;
using fault_lab::Video;
using fault_lab::VideoError;

namespace {

using Path = std::filesystem::path;

constexpr std::uint32_t kWidth = 72;
constexpr std::uint32_t kHeight = 66;
constexpr std::string_view kHeader = "YUV4MPEG2 W72 H66 F25:1 Ip A1:1 Cmono";

// Empty, and gone at the end.
class Folder {
 public:
  Folder()
      : path_(std::filesystem::temp_directory_path() /
              "camera_fault_lab_video_test") {
    std::filesystem::remove_all(path_);
    std::filesystem::create_directory(path_);
  }
  ~Folder() {
    std::error_code ignored;
    std::filesystem::remove_all(path_, ignored);
  }
  Folder(const Folder&) = delete;
  Folder& operator=(const Folder&) = delete;

  Path write(const std::string& name, const std::string& bytes) const {
    Path file = path_ / name;
    std::ofstream(file, std::ios::binary) << bytes;
    return file;
  }
  const Path& path() const { return path_; }

 private:
  Path path_;
};

// The pixels of an image, from 0. A byte 10 looks like the end of a line.
std::string pixels_of(std::uint32_t index) {
  std::string pixels(std::size_t{kWidth} * kHeight, '\0');
  for (std::size_t i = 0; i < pixels.size(); ++i) {
    pixels[i] = static_cast<char>((i * 7 + std::size_t{index} * 31) % 256);
  }
  return pixels;
}

std::string video_of(std::uint32_t count) {
  std::string bytes = std::string(kHeader) + "\n";
  for (std::uint32_t i = 0; i < count; ++i) {
    // The parameters make the distances between the images uneven.
    bytes += (i % 2 == 0 ? "FRAME\n" : "FRAME Ip Xeven\n") + pixels_of(i);
  }
  return bytes;
}

std::string image_of(const Camera& camera, std::uint64_t number) {
  std::string image(camera.payload_size(), '\0');
  camera.render(number, reinterpret_cast<std::uint8_t*>(image.data()));
  return image;
}

// Whether the file is refused with this reason.
bool refused(const Path& file, const std::string& reason) {
  try {
    const Video video(file);
  } catch (const VideoError& error) {
    if (error.what() == reason) {
      return true;
    }
    std::fprintf(stderr, "another message: %s\n", error.what());
    return false;
  }
  std::fprintf(stderr, "not refused: %s\n", reason.c_str());
  return false;
}

void test_every_image_is_as_in_the_file() {
  const Folder folder;
  Video video(folder.write("a.y4m", video_of(5)));
  CHECK(video.format().width == kWidth);
  CHECK(video.format().height == kHeight);
  CHECK(video.format().frame_rate == 25);
  CHECK(video.count() == 5);
  std::string image(video.format().image_bytes(), '\0');
  for (const std::uint32_t index : {4U, 0U, 1U, 3U, 2U}) {
    video.read(index, reinterpret_cast<std::uint8_t*>(image.data()));
    CHECK(image == pixels_of(index));
  }
}

void test_headers_that_work() {
  const Folder folder;
  const std::string image = "\nFRAME\n" + pixels_of(0);
  for (const char* const header :
       {"YUV4MPEG2 W72 H66 F25:1 Cmono", "YUV4MPEG2 Cmono F25:1 H66 W72 I?",
        "YUV4MPEG2 W72 H66 F25:1 Ip A0:0 Cmono XYSCSS=MONO Xanother"}) {
    CHECK(Video(folder.write("a.y4m", header + image)).count() == 1);
  }
  const Video film(
      folder.write("b.y4m", "YUV4MPEG2 W72 H66 F30000:1001 Cmono" + image));
  CHECK(film.format().frame_rate == 30000.0 / 1001);
}

void test_headers_that_do_not_work() {
  const Folder folder;
  const auto header_refused = [&](const std::string& parameters,
                                  const std::string& reason) {
    return refused(folder.write("a.y4m", "YUV4MPEG2 " + parameters +
                                             "\nFRAME\n" + pixels_of(0)),
                   reason);
  };
  CHECK(header_refused("W72 H66 F25:1",
                       "the video is in color (no parameter C means 4:2:0), "
                       "and only Cmono works"));
  for (const std::string color : {"420jpeg", "444", "mono10", ""}) {
    CHECK(
        header_refused("W72 H66 F25:1 C" + color,
                       "the pixels have to be Cmono, not \"C" + color + "\""));
  }
  for (const std::string order : {"t", "b", "m", ""}) {
    CHECK(header_refused(
        "W72 H66 F25:1 Cmono I" + order,
        "the video has to be progressive (Ip), not \"I" + order + "\""));
  }
  for (const std::string width :
       {"0", "56", "70", "4104", "-72", "72.0", "", "99999999999999999999"}) {
    CHECK(header_refused("H66 F25:1 Cmono W" + width,
                         "the width has to be from 64 to 4096 in steps of 8, "
                         "not \"" +
                             width + "\""));
  }
  CHECK(header_refused("W72 H67 F25:1 Cmono",
                       "the height has to be from 64 to 4096 in steps of 2, "
                       "not \"67\""));
  for (const std::string rate :
       {"0:0", "25:0", "0:1", "1:2", "1001:1", "25", "25:", ":1", "", "a:b"}) {
    CHECK(header_refused("W72 H66 Cmono F" + rate,
                         "the frame rate has to be from 1 to 1000 images per "
                         "second, not \"" +
                             rate + "\""));
  }
  CHECK(header_refused("W72 F25:1 Cmono", "the parameter H is missing"));
  CHECK(header_refused("W72 W72 H66 F25:1 Cmono",
                       "the parameter W is there twice"));
  CHECK(header_refused("W72 H66 F25:1 Cmono Z\x1b[1m",
                       "unknown parameter \"Z?[1m\""));
}

void test_files_that_do_not_work() {
  const Folder folder;
  const std::string other = "this is not a video in the format Y4M";
  CHECK(refused(folder.path() / "none.y4m", "there is no such file"));
  CHECK(refused(folder.path(), "this is not a file"));
  CHECK(refused(folder.write("a.y4m", ""), other));
  CHECK(refused(folder.write("a.y4m", "YUV4MPEG W72\n"), other));
  CHECK(refused(
      folder.write("a.y4m", "YUV4MPEG2" + std::string(1U << 20U, ' ')), other));
  CHECK(refused(folder.write("a.y4m", video_of(0)), "the video has no images"));

  const std::string whole = video_of(2);
  const std::size_t first = video_of(1).size();
  for (const std::size_t size : {first + 1, first + 14, whole.size() - 1}) {
    CHECK(refused(folder.write("a.y4m", whole.substr(0, size)),
                  "image 2 is cut off or damaged"));
  }
  CHECK(refused(folder.write("a.y4m", video_of(1) + "\n"),
                "image 2 does not begin with FRAME"));
  CHECK(refused(folder.write("a.y4m", video_of(1) + "FRAMES\n" + pixels_of(1)),
                "image 2 does not begin with FRAME"));
}

void test_a_header_that_ends_anywhere() {
  const Folder folder;
  const std::string whole = std::string(kHeader) + "\nFRAME\n";
  for (std::size_t size = 0; size < whole.size(); ++size) {
    const Path file = folder.write("a.y4m", whole.substr(0, size));
    bool is_refused = false;
    try {
      const Video video(file);
    } catch (const VideoError&) {
      is_refused = true;
    }
    CHECK(is_refused);
  }
}

void test_a_file_that_becomes_shorter() {
  const Folder folder;
  const Path file = folder.write("a.y4m", video_of(3));
  Video video(file);
  std::filesystem::resize_file(file, video_of(2).size() + 100);
  std::string image(video.format().image_bytes(), '\0');
  auto* const out = reinterpret_cast<std::uint8_t*>(image.data());
  bool is_refused = false;
  try {
    video.read(2, out);
  } catch (const VideoError&) {
    is_refused = true;
  }
  CHECK(is_refused);
  // What is still there can be read after the failure.
  video.read(1, out);
  CHECK(image == pixels_of(1));
}

// The camera with this line in its settings, in the folder of the video.
Settings settings_with(const Folder& folder, const std::string& text) {
  return parse_settings(text, folder.path() / "s.yaml");
}

Access write_integer(Camera& camera, Register target, std::uint8_t value) {
  const std::vector<std::uint8_t> bytes = {value, 0, 0, 0};
  return camera.write(static_cast<std::uint64_t>(target), bytes.data(),
                      bytes.size());
}

void test_the_camera_sends_the_video() {
  const Folder folder;
  folder.write("a.y4m", video_of(3));
  Camera camera(settings_with(folder, "camera: {video: a.y4m}").camera);
  CHECK(camera.width() == kWidth);
  CHECK(camera.height() == kHeight);
  CHECK(camera.time_of(1) == 40'000'000);
  for (std::uint32_t number = 1; number <= 7; ++number) {
    CHECK(image_of(camera, number) == pixels_of((number - 1) % 3));
  }
  CHECK(write_integer(camera, Register::kWidth, kWidth) == Access::kOk);
  CHECK(write_integer(camera, Register::kWidth, kWidth + 8) ==
        Access::kInvalidValue);
  CHECK(write_integer(camera, Register::kHeight, kHeight) == Access::kOk);
  CHECK(write_integer(camera, Register::kHeight, kHeight - 2) ==
        Access::kInvalidValue);
  CHECK(write_integer(camera, Register::kTestPattern,
                      fault_lab::kTestPatternOff) == Access::kOk);
  for (const auto& pattern : fault_lab::kTestPatterns.entries) {
    CHECK(write_integer(camera, Register::kTestPattern,
                        static_cast<std::uint8_t>(pattern.value)) ==
          Access::kInvalidValue);
  }
}

void test_the_settings_can_change_only_the_frame_rate() {
  const Folder folder;
  folder.write("a.y4m", video_of(1));
  const Camera camera(
      settings_with(folder, "camera: {fps: 5, video: a.y4m}").camera);
  CHECK(camera.time_of(1) == 200'000'000);

  const auto settings_refused = [&](const std::string& text,
                                    const std::string& line_and_reason) {
    try {
      settings_with(folder, text);
    } catch (const SettingsError& error) {
      const std::string file = (folder.path() / "s.yaml").u8string();
      return error.what() == file + ":" + line_and_reason;
    }
    return false;
  };
  for (const std::string item : {"width: 72", "height: 66", "pattern: ramp"}) {
    const std::string name = item.substr(0, item.find(':'));
    CHECK(settings_refused(
        "camera:\n  video: a.y4m\n  " + item + "\n",
        "3: " + name + " cannot be together with video, which decides it"));
  }
  const std::string missing = (folder.path() / "b.y4m").u8string();
  CHECK(
      settings_refused("camera:\n  video: b.y4m\n",
                       "2: video \"" + missing + "\": there is no such file"));
  CHECK(settings_refused("camera: {video: ''}\n",
                         "1: video needs the path of a file"));
  // The log would delete the video.
  CHECK(settings_refused("log: ./a.y4m\ncamera: {video: a.y4m}\n",
                         "1: log is the video itself"));
}

}  // namespace

int main() {
  test_every_image_is_as_in_the_file();
  test_headers_that_work();
  test_headers_that_do_not_work();
  test_files_that_do_not_work();
  test_a_header_that_ends_anywhere();
  test_a_file_that_becomes_shorter();
  test_the_camera_sends_the_video();
  test_the_settings_can_change_only_the_frame_rate();
}
