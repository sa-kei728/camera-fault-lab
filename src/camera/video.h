// A video file whose images the camera sends instead of a test pattern.
// docs/interfaces/settings.md says which files work.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace fault_lab {

// Why a video does not work. The text does not name the file.
class VideoError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

// What the first line of the file says.
struct VideoFormat {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  double frame_rate = 0;  // Hz

  std::uint32_t image_bytes() const { return width * height; }
};

// Keeps the file open, and in memory only where each image begins. Two threads
// must not read at the same time.
class Video {
 public:
  // Checks the whole file, so that a mistake shows before the first image.
  explicit Video(const std::filesystem::path& file);

  const std::filesystem::path& file() const { return file_; }
  const VideoFormat& format() const { return format_; }
  std::uint64_t count() const { return starts_.size(); }

  // Writes image_bytes() bytes: the pixels of this image, from 0.
  void read(std::uint64_t index, std::uint8_t* out);

 private:
  std::filesystem::path file_;
  std::ifstream stream_;
  VideoFormat format_;
  std::vector<std::uint64_t> starts_;  // of the pixels, from the file's start
};

}  // namespace fault_lab
