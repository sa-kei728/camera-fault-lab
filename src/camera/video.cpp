#include "camera/video.h"

#include <algorithm>
#include <charconv>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>

#include "camera/limits.h"

namespace fault_lab {
namespace {

using Path = std::filesystem::path;

// A line of the format is text of this many bytes at most. Without a limit, a
// file without a line end would be read into memory as a whole.
constexpr std::size_t kMaxLineBytes = 256;

constexpr std::string_view kSignature = "YUV4MPEG2";
constexpr std::string_view kImageMark = "FRAME";

std::ifstream open(const Path& file) {
  std::error_code error;
  const auto status = std::filesystem::status(file, error);
  if (status.type() == std::filesystem::file_type::not_found) {
    throw VideoError("there is no such file");
  }
  // Opening a pipe would wait for a writer.
  if (std::filesystem::exists(status) &&
      !std::filesystem::is_regular_file(status)) {
    throw VideoError("this is not a file");
  }
  std::ifstream stream(file, std::ios::binary);
  if (!stream) {
    throw VideoError("the file cannot be read");
  }
  return stream;
}

// Empty when the file has fewer bytes there, or cannot be read any more.
std::string bytes_at(std::ifstream& stream, std::uint64_t start,
                     std::size_t size) {
  std::string bytes(size, '\0');
  stream.clear();
  stream.seekg(static_cast<std::streamoff>(start));
  stream.read(bytes.data(), static_cast<std::streamsize>(size));
  bytes.resize(static_cast<std::size_t>(stream.gcount()));
  return bytes;
}

// The line that begins there, without its end. Nothing if it has no end.
std::optional<std::string> line_at(std::ifstream& stream, std::uint64_t start) {
  std::string line = bytes_at(stream, start, kMaxLineBytes);
  const std::size_t end = line.find('\n');
  if (end == std::string::npos) {
    return std::nullopt;
  }
  line.resize(end);
  return line;
}

// Whether the line is this word, alone or with parameters after it.
bool begins_with_word(const std::string& line, std::string_view word) {
  return line.compare(0, word.size(), word) == 0 &&
         (line.size() == word.size() || line[word.size()] == ' ');
}

// For messages. A damaged file could have anything here.
std::string quoted(std::string text) {
  std::replace_if(
      text.begin(), text.end(),
      [](char letter) { return letter < ' ' || letter > '~'; }, '?');
  return "\"" + text + "\"";
}

// The parameters of the first line: a letter, and its value.
using Parameters = std::map<char, std::string>;

Parameters parameters_of(const std::string& line) {
  std::istringstream words(line.substr(kSignature.size()));
  Parameters parameters;
  std::string word;
  while (words >> word) {
    const char letter = word.front();
    if (letter == 'X') {
      continue;  // a comment, and there may be many
    }
    if (std::string("WHFIAC").find(letter) == std::string::npos) {
      throw VideoError("unknown parameter " + quoted(word));
    }
    if (!parameters.emplace(letter, word.substr(1)).second) {
      throw VideoError("the parameter " + std::string(1, letter) +
                       " is there twice");
    }
  }
  return parameters;
}

std::string value_of(const Parameters& parameters, char letter) {
  const auto found = parameters.find(letter);
  if (found == parameters.end()) {
    throw VideoError("the parameter " + std::string(1, letter) + " is missing");
  }
  return found->second;
}

std::optional<std::uint32_t> to_integer(const std::string& text) {
  std::uint32_t number = 0;
  const char* const end = text.data() + text.size();
  const auto result = std::from_chars(text.data(), end, number);
  if (result.ec != std::errc() || result.ptr != end) {
    return std::nullopt;
  }
  return number;
}

std::uint32_t size_of(const std::string& name, const std::string& text,
                      const IntegerRange& range) {
  const auto size = to_integer(text);
  if (!size || !range.contains(*size)) {
    throw VideoError("the " + name + " has to be from " +
                     std::to_string(range.min) + " to " +
                     std::to_string(range.max) + " in steps of " +
                     std::to_string(range.step) + ", not " + quoted(text));
  }
  return *size;
}

// The format has a fraction, such as 30000:1001.
double frame_rate_of(const std::string& text) {
  const std::size_t colon = std::min(text.find(':'), text.size());
  const auto images = to_integer(text.substr(0, colon));
  const auto seconds =
      to_integer(text.substr(std::min(colon + 1, text.size())));
  // Not a number for 0:0, which means unknown. No range has it.
  const double rate = images && seconds ? static_cast<double>(*images) /
                                              static_cast<double>(*seconds)
                                        : 0;
  if (!kFrameRateRange.contains(rate)) {
    std::ostringstream reason;
    reason << "the frame rate has to be from " << kFrameRateRange.min << " to "
           << kFrameRateRange.max << " images per second, not " << quoted(text);
    throw VideoError(reason.str());
  }
  return rate;
}

void check_pixels(const Parameters& parameters) {
  const auto color = parameters.find('C');
  if (color == parameters.end()) {
    throw VideoError(
        "the video is in color (no parameter C means 4:2:0), "
        "and only Cmono works");
  }
  if (color->second != "mono") {
    throw VideoError("the pixels have to be Cmono, not " +
                     quoted("C" + color->second));
  }
  const auto order = parameters.find('I');
  if (order != parameters.end() && order->second != "p" &&
      order->second != "?") {
    throw VideoError("the video has to be progressive (Ip), not " +
                     quoted("I" + order->second));
  }
}

VideoFormat format_of(const std::string& line) {
  const Parameters parameters = parameters_of(line);
  check_pixels(parameters);
  VideoFormat format;
  format.width = size_of("width", value_of(parameters, 'W'), kWidthRange);
  format.height = size_of("height", value_of(parameters, 'H'), kHeightRange);
  format.frame_rate = frame_rate_of(value_of(parameters, 'F'));
  return format;
}

// Where the pixels of each image begin. The line before them can have
// parameters, so its length is known only after reading it.
std::vector<std::uint64_t> find_images(std::ifstream& stream,
                                       std::uint64_t start, std::uint64_t end,
                                       std::uint64_t image_bytes) {
  std::vector<std::uint64_t> starts;
  while (start < end) {
    const std::string image = "image " + std::to_string(starts.size() + 1);
    const auto line = line_at(stream, start);
    if (line && !begins_with_word(*line, kImageMark)) {
      throw VideoError(image + " does not begin with FRAME");
    }
    const std::uint64_t pixels = start + (line ? line->size() + 1 : 0);
    if (!line || end - pixels < image_bytes) {
      throw VideoError(image + " is cut off or damaged");
    }
    starts.push_back(pixels);
    start = pixels + image_bytes;
  }
  if (starts.empty()) {
    throw VideoError("the video has no images");
  }
  return starts;
}

}  // namespace

Video::Video(const Path& file) : file_(file), stream_(open(file)) {
  const auto line = line_at(stream_, 0);
  if (!line || !begins_with_word(*line, kSignature)) {
    throw VideoError("this is not a video in the format Y4M");
  }
  format_ = format_of(*line);
  std::error_code error;
  const std::uint64_t end = std::filesystem::file_size(file, error);
  if (error) {
    throw VideoError("the file cannot be read");
  }
  starts_ = find_images(stream_, line->size() + 1, end, format_.image_bytes());
}

void Video::read(std::uint64_t index, std::uint8_t* out) {
  const std::streamsize size = format_.image_bytes();
  stream_.clear();  // an earlier failure would stay
  stream_.seekg(static_cast<std::streamoff>(starts_.at(index)));
  stream_.read(reinterpret_cast<char*>(out), size);
  if (stream_.gcount() != size) {
    throw VideoError("image " + std::to_string(index + 1) +
                     " cannot be read any more");
  }
}

}  // namespace fault_lab
