#include "camera/settings.h"

#include <yaml-cpp/eventhandler.h>
#include <yaml-cpp/yaml.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdlib>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <system_error>
#include <utility>

#include "camera/limits.h"
#include "camera/video.h"

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace fault_lab {
namespace {

using Path = std::filesystem::path;

template <typename Value, std::size_t Count>
using Names = std::array<std::pair<const char*, Value>, Count>;

constexpr Names<Pace, 2> kPaces = {
    {{"realtime", Pace::kRealtime}, {"wait", Pace::kWait}}};
constexpr Names<std::uint32_t, 3> kPatterns = {
    {{"ramp", kTestPatternHorizontalRampMoving},
     {"line", kTestPatternVerticalLineMoving},
     {"counter", kTestPatternFrameCounter}}};

// A mistake, before it is known in which file.
struct Mistake : std::runtime_error {
  Mistake(int line_from_1, const std::string& reason)
      : std::runtime_error(reason), line(line_from_1) {}
  int line;
};

std::string quoted(const std::string& text) { return "\"" + text + "\""; }

int line_of(const YAML::Mark& mark) { return mark.line + 1; }

std::string place_of(const Path& file, int line) {
  return file.u8string() + ":" + std::to_string(line);
}

// The value of one name, and the line of the name.
struct Item {
  std::string name;
  YAML::Node value;
  int line;

  [[noreturn]] void refuse(const std::string& reason) const {
    throw Mistake{line, name + " " + reason};
  }
  std::string text() const {
    if (!value.IsScalar()) {
      refuse("needs one value");
    }
    return value.Scalar();
  }
};

using Items = std::map<std::string, Item>;

// yaml-cpp does not mind an unknown name, nor the same name twice.
Items items_of(const YAML::Node& map, int line, const std::string& owner,
               std::initializer_list<const char*> known) {
  if (!map.IsMap()) {
    throw Mistake{line, owner + " needs names with values"};
  }
  Items items;
  for (const auto& entry : map) {
    const int entry_line = line_of(entry.first.Mark());
    const std::string name = entry.first.IsScalar() ? entry.first.Scalar() : "";
    if (std::find(known.begin(), known.end(), name) == known.end()) {
      throw Mistake{entry_line,
                    "unknown name " + quoted(name) + " in " + owner};
    }
    if (!items.emplace(name, Item{name, entry.second, entry_line}).second) {
      throw Mistake{entry_line, name + " is there twice"};
    }
  }
  return items;
}

const Item* find(const Items& items, const char* name) {
  const auto found = items.find(name);
  return found == items.end() ? nullptr : &found->second;
}

// The conversion of yaml-cpp would read 010 as 8, and 1.5 as an error without
// a reason.
template <typename Number>
std::optional<Number> to_number(const std::string& text) {
  Number number{};
  const char* const end = text.data() + text.size();
  const auto result = std::from_chars(text.data(), end, number);
  if (result.ec != std::errc() || result.ptr != end) {
    return std::nullopt;
  }
  return number;
}

template <typename Number>
std::string to_text(Number number) {
  std::ostringstream text;
  text << number;
  return text.str();
}

std::string to_text(const IntegerRange& range) {
  const std::string limits = "an integer from " + std::to_string(range.min) +
                             " to " + std::to_string(range.max);
  return range.step == 1 ? limits
                         : limits + " in steps of " + to_text(range.step);
}

std::string to_text(const FloatRange& range) {
  return "a number from " + to_text(range.min) + " to " + to_text(range.max);
}

std::string to_text(const FractionRange& /*range*/) {
  return "a number from 0 to less than 1";
}

template <typename Number, typename Range>
Number number_in(const Range& range, const Item& item) {
  const std::string text = item.text();
  const auto number = to_number<Number>(text);
  if (!number || !range.contains(*number)) {
    item.refuse("has to be " + to_text(range) + ", not " + quoted(text));
  }
  return *number;
}

// The number of an image or of a start.
std::uint64_t count_from_1(const Item& item) {
  const std::string text = item.text();
  const auto number = to_number<std::uint64_t>(text);
  if (!number || *number == 0) {
    item.refuse("has to be an integer of 1 or more, not " + quoted(text));
  }
  return *number;
}

template <typename Value, std::size_t Count>
Value one_of(const Names<Value, Count>& names, const Item& item) {
  const std::string text = item.text();
  std::string all;
  for (const auto& [name, value] : names) {
    if (text == name) {
      return value;
    }
    all += all.empty() ? "" : ", ";
    all += name;
  }
  item.refuse("has to be one of " + all + ", not " + quoted(text));
}

Path path_of(const Item& item) {
  const std::string text = item.text();
  if (text.empty()) {
    item.refuse("needs the path of a file");
  }
  try {
    Path path = std::filesystem::u8path(text);
    // On Linux, only a conversion finds bytes that are not UTF-8.
    static_cast<void>(path.u32string());
    return path;
  } catch (const std::system_error&) {
    item.refuse("is not a path in UTF-8");
  }
}

// A relative path begins in the folder of the settings file.
Path path_from(const Path& settings_file, const Item& item) {
  return (settings_file.parent_path() / path_of(item)).make_preferred();
}

std::shared_ptr<Video> video_of(const Item& item, const Path& settings_file) {
  const Path file = path_from(settings_file, item);
  try {
    return std::make_shared<Video>(file);
  } catch (const VideoError& error) {
    item.refuse(quoted(file.u8string()) + ": " + error.what());
  }
}

void use_video(const Item& item, const Items& items, const Path& settings_file,
               CameraSettings& camera) {
  for (const char* const name : {"width", "height", "pattern"}) {
    if (const Item* const other = find(items, name)) {
      other->refuse("cannot be together with video, which decides it");
    }
  }
  camera.video = video_of(item, settings_file);
  const VideoFormat& format = camera.video->format();
  camera.width = format.width;
  camera.height = format.height;
  camera.frame_rate = format.frame_rate;
  camera.test_pattern = kTestPatternOff;
}

CameraSettings camera_of(const Item& item, const Path& file) {
  const Items items = items_of(item.value, item.line, item.name,
                               {"width", "height", "fps", "pattern", "video"});
  CameraSettings camera;
  if (const Item* const video = find(items, "video")) {
    use_video(*video, items, file, camera);
  }
  if (const Item* const width = find(items, "width")) {
    camera.width = number_in<std::uint32_t>(kWidthRange, *width);
  }
  if (const Item* const height = find(items, "height")) {
    camera.height = number_in<std::uint32_t>(kHeightRange, *height);
  }
  if (const Item* const fps = find(items, "fps")) {
    camera.frame_rate = number_in<double>(kFrameRateRange, *fps);
  }
  if (const Item* const pattern = find(items, "pattern")) {
    camera.test_pattern = one_of(kPatterns, *pattern);
  }
  return camera;
}

const Item& required(const Items& items, const char* name, int line) {
  const Item* const item = find(items, name);
  if (item == nullptr) {
    throw Mistake{line, "the failure has no " + std::string(name)};
  }
  return *item;
}

// An item that one kind of failure has to have, and that no other may have.
const Item* only_for(FaultKind kind, const Items& items, const char* name,
                     const Fault& fault, int line) {
  if (fault.kind == kind) {
    return &required(items, name, line);
  }
  if (const Item* const item = find(items, name)) {
    item->refuse("does not belong to " + std::string(name_of(fault.kind)));
  }
  return nullptr;
}

Fault fault_of(const YAML::Node& node, int line) {
  const Items items = items_of(node, line, "a failure",
                               {"frame", "kind", "filled", "ms", "start"});
  Fault fault;
  fault.image = count_from_1(required(items, "frame", line));
  fault.kind = one_of(kFaultKinds, required(items, "kind", line));
  if (const Item* const filled =
          only_for(FaultKind::kIncomplete, items, "filled", fault, line)) {
    fault.filled = number_in<double>(kFilledRange, *filled);
  }
  if (const Item* const stall =
          only_for(FaultKind::kStall, items, "ms", fault, line)) {
    fault.stall_ms = number_in<std::uint32_t>(kStallRange, *stall);
  }
  if (const Item* const start = find(items, "start")) {
    fault.only_start = count_from_1(*start);
  }
  return fault;
}

// Whether there is a start at which both would hit the same image.
bool collide(const Fault& one, const Fault& other) {
  return one.image == other.image &&
         (one.only_start == 0 || other.only_start == 0 ||
          one.only_start == other.only_start);
}

std::vector<Fault> faults_of(const Item& item) {
  if (!item.value.IsSequence()) {
    item.refuse("needs a list");
  }
  std::vector<Fault> faults;
  for (const YAML::Node& node : item.value) {
    if (node.IsNull()) {
      // yaml-cpp gives such a node the line of what comes after it.
      item.refuse("has nothing as its failure " +
                  std::to_string(faults.size() + 1));
    }
    const int line = line_of(node.Mark());
    const Fault fault = fault_of(node, line);
    if (std::any_of(faults.begin(), faults.end(), [&](const Fault& earlier) {
          return collide(earlier, fault);
        })) {
      throw Mistake{line, "image " + std::to_string(fault.image) +
                              " has two failures at the same start"};
    }
    faults.push_back(fault);
  }
  return faults;
}

Path log_of(const Item& item, const Path& file, const CameraSettings& camera) {
  Path log = path_from(file, item);
  // The log begins empty, so the settings or the video would be lost.
  std::error_code no_such_file;
  if (std::filesystem::equivalent(log, file, no_such_file)) {
    item.refuse("is the settings file itself");
  }
  if (camera.video &&
      std::filesystem::equivalent(log, camera.video->file(), no_such_file)) {
    item.refuse("is the video itself");
  }
  return log;
}

Settings settings_of(const YAML::Node& root, const Path& file) {
  const Items items = items_of(root, line_of(root.Mark()), "the settings",
                               {"camera", "pace", "log", "faults"});
  Settings settings;
  if (const Item* const camera = find(items, "camera")) {
    settings.camera = camera_of(*camera, file);
  }
  if (const Item* const pace = find(items, "pace")) {
    settings.pace = one_of(kPaces, *pace);
  }
  if (const Item* const log = find(items, "log")) {
    settings.log = log_of(*log, file, settings.camera);
    settings.log_place = place_of(file, log->line);
  }
  if (const Item* const faults = find(items, "faults")) {
    settings.faults = faults_of(*faults);
  }
  return settings;
}

// Refuses a second document in the text, and does nothing else. YAML::LoadAll
// is no help: it ends at an empty document, and says nothing about the rest.
class OneDocument : public YAML::EventHandler {
 public:
  void OnDocumentStart(const YAML::Mark& mark) override {
    if (begun_) {
      throw Mistake{line_of(mark), "a second document begins"};
    }
    begun_ = true;
  }
  void OnDocumentEnd() override {}
  void OnNull(const YAML::Mark& /*mark*/, YAML::anchor_t /*anchor*/) override {}
  void OnAlias(const YAML::Mark& /*mark*/, YAML::anchor_t /*anchor*/) override {
  }
  void OnScalar(const YAML::Mark& /*mark*/, const std::string& /*tag*/,
                YAML::anchor_t /*anchor*/,
                const std::string& /*value*/) override {}
  void OnSequenceStart(const YAML::Mark& /*mark*/, const std::string& /*tag*/,
                       YAML::anchor_t /*anchor*/,
                       YAML::EmitterStyle::value /*style*/) override {}
  void OnSequenceEnd() override {}
  void OnMapStart(const YAML::Mark& /*mark*/, const std::string& /*tag*/,
                  YAML::anchor_t /*anchor*/,
                  YAML::EmitterStyle::value /*style*/) override {}
  void OnMapEnd() override {}

 private:
  bool begun_ = false;
};

Settings parse(const std::string& text, const Path& file) {
  std::istringstream stream(text);
  YAML::Parser parser(stream);
  OneDocument one;
  while (parser.HandleNextDocument(one)) {
  }
  const YAML::Node root = YAML::Load(text);
  return root.IsNull() ? Settings{} : settings_of(root, file);
}

// Empty when the variable is not set. The path may have any characters.
Path settings_path() {
#ifdef _WIN32
  // Not getenv: it does not know what the application set after the start.
  const Path name = kSettingsVariable;
  std::wstring value(GetEnvironmentVariableW(name.c_str(), nullptr, 0), L'\0');
  value.resize(GetEnvironmentVariableW(name.c_str(), value.data(),
                                       static_cast<DWORD>(value.size())));
  return value;
#else
  const char* const value = std::getenv(kSettingsVariable);
  return value == nullptr ? "" : value;
#endif
}

}  // namespace

Settings parse_settings(const std::string& text, const Path& file) {
  const auto error = [&](int line, const std::string& reason) {
    return SettingsError(place_of(file, line) + ": " + reason);
  };
  try {
    return parse(text, file);
  } catch (const Mistake& mistake) {
    throw error(mistake.line, mistake.what());
  } catch (const YAML::Exception& exception) {
    throw error(line_of(exception.mark), exception.msg);
  }
}

Settings load_settings(const Path& file) {
  std::error_code ignored;
  std::ifstream stream(file, std::ios::binary);
  // On Linux, a folder can be opened like a file.
  if (!stream || std::filesystem::is_directory(file, ignored)) {
    throw SettingsError(file.u8string() + ": cannot read the settings file");
  }
  const std::string text((std::istreambuf_iterator<char>(stream)),
                         std::istreambuf_iterator<char>());
  return parse_settings(text, file);
}

Settings settings_from_environment() {
  const Path file = settings_path();
  return file.empty() ? Settings{} : load_settings(file);
}

}  // namespace fault_lab
