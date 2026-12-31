// Tests the functions of GenTL directly, for what Harvester never does.
#include <GenTL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "camera/registers.h"
#include "check.h"
#include "gentl/producer.h"

using namespace GenTL;

namespace {

using fault_lab::FaultKind;
using fault_lab::Pace;
using fault_lab::Producer;
using fault_lab::Register;
using fault_lab::Settings;
using fault_lab::SettingsError;

constexpr std::size_t kImageBytes = std::size_t{640} * 480;
constexpr auto kParamsLockedAddress =
    static_cast<std::uint64_t>(Register::kParamsLocked);

template <typename Open>
std::string first_id(Open&& get_id) {
  char text[64] = {};
  std::size_t size = sizeof text;
  CHECK(get_id(text, &size) == GC_ERR_SUCCESS);
  CHECK(size == std::strlen(text) + 1);
  return text;
}

// Asks one of the functions that end in Info for a number.
template <typename Number, typename Ask>
Number info(Ask&& ask) {
  Number value = {};
  INFO_DATATYPE type = INFO_DATATYPE_UNKNOWN;
  std::size_t size = sizeof value;
  CHECK(ask(&type, static_cast<void*>(&value), &size) == GC_ERR_SUCCESS);
  CHECK(type != INFO_DATATYPE_UNKNOWN);
  CHECK(size == sizeof value);
  return value;
}

// Asks one of them for a text.
template <typename Ask>
std::string text_info(Ask&& ask) {
  INFO_DATATYPE type = INFO_DATATYPE_UNKNOWN;
  const std::string text =
      first_id([&](char* out, size_t* size) { return ask(&type, out, size); });
  CHECK(type == INFO_DATATYPE_STRING);
  return text;
}

// Everything from the library to the stream, open.
struct Session {
  TL_HANDLE system = nullptr;
  IF_HANDLE interface_handle = nullptr;
  DEV_HANDLE device = nullptr;
  PORT_HANDLE port = nullptr;
  DS_HANDLE stream = nullptr;
  EVENT_HANDLE event = nullptr;

  Session() {
    CHECK(GCInitLib() == GC_ERR_SUCCESS);
    CHECK(TLOpen(&system) == GC_ERR_SUCCESS);
    const std::string interface_id = first_id([&](char* text, size_t* size) {
      return TLGetInterfaceID(system, 0, text, size);
    });
    CHECK(TLOpenInterface(system, interface_id.c_str(), &interface_handle) ==
          GC_ERR_SUCCESS);
    open_camera();
  }
  ~Session() { CHECK(GCCloseLib() == GC_ERR_SUCCESS); }
  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;

  // Everything from the device to the stream. Again after DevClose, too.
  void open_camera() {
    CHECK(open_device(&device) == GC_ERR_SUCCESS);
    CHECK(DevGetPort(device, &port) == GC_ERR_SUCCESS);
    const std::string stream_id = first_id([&](char* text, size_t* size) {
      return DevGetDataStreamID(device, 0, text, size);
    });
    CHECK(DevOpenDataStream(device, stream_id.c_str(), &stream) ==
          GC_ERR_SUCCESS);
    CHECK(GCRegisterEvent(stream, EVENT_NEW_BUFFER, &event) == GC_ERR_SUCCESS);
  }

  GC_ERROR open_device(DEV_HANDLE* handle) const {
    const std::string id = first_id([&](char* text, size_t* size) {
      return IFGetDeviceID(interface_handle, 0, text, size);
    });
    return IFOpenDevice(interface_handle, id.c_str(), DEVICE_ACCESS_EXCLUSIVE,
                        handle);
  }

  GC_ERROR write(Register target, std::uint32_t value) const {
    std::size_t size = sizeof value;
    return GCWritePort(port, static_cast<std::uint64_t>(target), &value, &size);
  }

  GC_ERROR read_width() const {
    std::uint32_t value = 0;
    std::size_t size = sizeof value;
    return GCReadPort(port, static_cast<std::uint64_t>(Register::kWidth),
                      &value, &size);
  }

  GC_ERROR start_camera() const {
    return write(Register::kAcquisitionStart, 1);
  }

  GC_ERROR start_stream(std::uint64_t count = GENTL_INFINITE) const {
    return DSStartAcquisition(stream, ACQ_START_FLAGS_DEFAULT, count);
  }
  GC_ERROR stop_stream() const {
    return DSStopAcquisition(stream, ACQ_STOP_FLAGS_DEFAULT);
  }

  // Lets the stream have this many buffers of its own, all in the queue.
  void add_buffers(int count) const {
    for (int i = 0; i < count; ++i) {
      BUFFER_HANDLE buffer = nullptr;
      CHECK(DSAllocAndAnnounceBuffer(stream, kImageBytes, nullptr, &buffer) ==
            GC_ERR_SUCCESS);
      CHECK(DSQueueBuffer(stream, buffer) == GC_ERR_SUCCESS);
    }
  }

  GC_ERROR wait(std::uint64_t timeout_ms) const {
    EVENT_NEW_BUFFER_DATA data = {};
    std::size_t size = sizeof data;
    return EventGetData(event, &data, &size, timeout_ms);
  }

  // The buffer with the next image, which has to be there within the time.
  BUFFER_HANDLE receive(std::uint64_t timeout_ms = 0) const {
    EVENT_NEW_BUFFER_DATA data = {};
    std::size_t size = sizeof data;
    CHECK(EventGetData(event, &data, &size, timeout_ms) == GC_ERR_SUCCESS);
    return data.BufferHandle;
  }

  template <typename Number>
  Number about(BUFFER_HANDLE buffer, BUFFER_INFO_CMD command) const {
    return info<Number>([&](auto... out) {
      return DSGetBufferInfo(stream, buffer, command, out...);
    });
  }
  std::uint64_t number_in(BUFFER_HANDLE buffer) const {
    return about<std::uint64_t>(buffer, BUFFER_INFO_FRAMEID);
  }
  // Also gives the buffer back.
  std::uint64_t receive_number() const {
    BUFFER_HANDLE buffer = receive();
    const std::uint64_t number = number_in(buffer);
    CHECK(DSQueueBuffer(stream, buffer) == GC_ERR_SUCCESS);
    return number;
  }

  std::uint64_t count(STREAM_INFO_CMD command) const {
    return info<std::uint64_t>(
        [&](auto... out) { return DSGetInfo(stream, command, out...); });
  }
  std::size_t waiting_images() const {
    return info<std::size_t>([&](auto... out) {
      return DSGetInfo(stream, STREAM_INFO_NUM_AWAIT_DELIVERY, out...);
    });
  }
};

// What most tests need: no failures, and no images that nobody asked for.
Settings quiet_settings() { return {Pace::kWait}; }

// Other settings than these, until the end of a test.
class With {
 public:
  explicit With(Settings settings, std::uint64_t (*clock)() = nullptr) {
    Producer::instance().load_settings = [settings = std::move(settings)] {
      return settings;
    };
    Producer::instance().starts = 0;
    if (clock != nullptr) {
      Producer::instance().clock = clock;
    }
  }
  ~With() {
    Producer::instance().load_settings = quiet_settings;
    Producer::instance().clock = fault_lab::steady_ns;
  }
  With(const With&) = delete;
  With& operator=(const With&) = delete;
};

// A clock that stands still until a test moves it.
std::uint64_t test_clock_ns = 0;
std::uint64_t test_clock() { return test_clock_ns; }

// At the 30 images in a second that the camera has at first. In the middle
// between two images, so that rounding does not matter.
void move_clock_past(std::uint64_t start_ns, std::uint64_t number) {
  test_clock_ns = start_ns + number * 1'000'000'000 / 30 + 10'000'000;
}

void test_before_init() {
  TL_HANDLE system = nullptr;
  CHECK(TLOpen(&system) == GC_ERR_NOT_INITIALIZED);
  CHECK(DSGetNumFlows(nullptr, nullptr) == GC_ERR_NOT_INITIALIZED);
}

void test_last_error() {
  GC_ERROR code = GC_ERR_SUCCESS;
  char text[128] = {};
  std::size_t size = 1;
  CHECK(GCCloseLib() == GC_ERR_NOT_INITIALIZED);
  CHECK(GCGetLastError(&code, text, &size) == GC_ERR_BUFFER_TOO_SMALL);
  size = sizeof text;
  CHECK(GCGetLastError(&code, text, &size) == GC_ERR_SUCCESS);
  CHECK(code == GC_ERR_NOT_INITIALIZED);
  CHECK(size == std::strlen(text) + 1);
}

// The settings are read again each time, so a corrected file is enough.
void test_a_mistake_in_the_settings() {
  const With settings({});
  Producer::instance().load_settings = []() -> Settings {
    throw SettingsError("s.yaml:2: a reason");
  };
  CHECK(GCInitLib() == GC_ERR_ERROR);
  GC_ERROR code = GC_ERR_SUCCESS;
  char text[128] = {};
  std::size_t size = sizeof text;
  CHECK(GCGetLastError(&code, text, &size) == GC_ERR_SUCCESS);
  CHECK(code == GC_ERR_ERROR);
  CHECK(std::string(text) == "s.yaml:2: a reason");
  Producer::instance().load_settings = quiet_settings;
  const Session session;
}

// Windows cannot replace or delete a video that is still open.
void test_the_library_closes_the_video() {
  const auto file =
      std::filesystem::temp_directory_path() / "camera_fault_lab_gentl.y4m";
  std::ofstream(file, std::ios::binary)
      << "YUV4MPEG2 W64 H64 F25:1 Cmono\nFRAME\n"
      << std::string(std::size_t{64} * 64, 'a');
  std::weak_ptr<fault_lab::Video> video;
  Producer::instance().load_settings = [&] {
    Settings settings = quiet_settings();
    settings.camera.video = std::make_shared<fault_lab::Video>(file);
    video = settings.camera.video;
    return settings;
  };
  {
    const Session session;
    CHECK(!video.expired());
  }
  CHECK(video.expired());
  Producer::instance().load_settings = quiet_settings;
  std::filesystem::remove(file);
}

void test_second_open_is_refused() {
  const Session session;
  DEV_HANDLE second = nullptr;
  CHECK(GCInitLib() == GC_ERR_RESOURCE_IN_USE);
  CHECK(session.open_device(&second) == GC_ERR_RESOURCE_IN_USE);
}

void test_wrong_handles() {
  const Session session;
  std::uint32_t count = 0;
  int other = 0;
  CHECK(DevGetNumDataStreams(nullptr, &count) == GC_ERR_INVALID_HANDLE);
  CHECK(DevGetNumDataStreams(&other, &count) == GC_ERR_INVALID_HANDLE);
  CHECK(DevGetNumDataStreams(session.stream, &count) == GC_ERR_INVALID_HANDLE);
  CHECK(DSQueueBuffer(session.stream, &other) == GC_ERR_INVALID_HANDLE);
  CHECK(DevGetNumDataStreams(session.device, nullptr) ==
        GC_ERR_INVALID_PARAMETER);
  CHECK(DevClose(session.device) == GC_ERR_SUCCESS);
  CHECK(session.wait(0) == GC_ERR_INVALID_HANDLE);
  CHECK(DSClose(session.stream) == GC_ERR_INVALID_HANDLE);
}

void test_lists_and_names() {
  const Session session;
  std::uint32_t count = 0;
  // What is there counts as a change only the first time.
  for (const bool is_new : {true, false}) {
    bool8_t changed = !is_new;
    CHECK(TLUpdateInterfaceList(session.system, &changed, 0) == GC_ERR_SUCCESS);
    CHECK((changed != 0) == is_new);
    changed = !is_new;
    CHECK(IFUpdateDeviceList(session.interface_handle, &changed, 0) ==
          GC_ERR_SUCCESS);
    CHECK((changed != 0) == is_new);
  }
  CHECK(TLGetNumInterfaces(session.system, &count) == GC_ERR_SUCCESS);
  CHECK(count == 1);
  CHECK(IFGetNumDevices(session.interface_handle, &count) == GC_ERR_SUCCESS);
  CHECK(count == 1);

  const std::string system_id =
      text_info([](auto... out) { return GCGetInfo(TL_INFO_ID, out...); });
  CHECK(system_id == text_info([&](auto... out) {
          return TLGetInfo(session.system, TL_INFO_ID, out...);
        }));
  const std::string interface_id = text_info([&](auto... out) {
    return IFGetInfo(session.interface_handle, INTERFACE_INFO_ID, out...);
  });
  CHECK(interface_id == text_info([&](auto... out) {
          return TLGetInterfaceInfo(session.system, interface_id.c_str(),
                                    INTERFACE_INFO_ID, out...);
        }));
  const std::string device_id = text_info([&](auto... out) {
    return DevGetInfo(session.device, DEVICE_INFO_ID, out...);
  });
  CHECK(device_id == text_info([&](auto... out) {
          return IFGetDeviceInfo(session.interface_handle, device_id.c_str(),
                                 DEVICE_INFO_ID, out...);
        }));
}

void test_ports() {
  const Session session;
  for (void* const port : {session.system, session.interface_handle,
                           session.device, session.port, session.stream}) {
    std::uint32_t count = 0;
    CHECK(GCGetNumPortURLs(port, &count) == GC_ERR_SUCCESS);
    CHECK(count == 1);
    const auto address = info<std::uint64_t>([&](auto... out) {
      return GCGetPortURLInfo(port, 0, URL_INFO_FILE_REGISTER_ADDRESS, out...);
    });
    const auto file_size = info<std::uint64_t>([&](auto... out) {
      return GCGetPortURLInfo(port, 0, URL_INFO_FILE_SIZE, out...);
    });
    std::string xml(file_size, ' ');
    std::size_t size = xml.size();
    CHECK(GCReadPort(port, address, xml.data(), &size) == GC_ERR_SUCCESS);
    CHECK(xml.rfind("<?xml", 0) == 0);
    // An application connects the port of this name with this handle.
    const std::string name = text_info([&](auto... out) {
      return GCGetPortInfo(port, PORT_INFO_PORTNAME, out...);
    });
    CHECK(xml.find("<Port Name=\"" + name + "\"/>") != std::string::npos);
    ++size;
    xml.resize(size);
    CHECK(GCReadPort(port, address, xml.data(), &size) ==
          GC_ERR_INVALID_ADDRESS);
  }

  const std::uint32_t locked = 1;
  std::size_t size = sizeof locked;
  CHECK(GCWritePort(session.system, kParamsLockedAddress, &locked, &size) ==
        GC_ERR_ACCESS_DENIED);
  CHECK(GCWritePort(session.port, kParamsLockedAddress, &locked, &size) ==
        GC_ERR_SUCCESS);
  std::uint32_t read = 0;
  CHECK(GCReadPort(session.port, kParamsLockedAddress, &read, &size) ==
        GC_ERR_SUCCESS);
  CHECK(read == locked);
}

void test_life_of_a_buffer() {
  const Session session;
  int mark = 0;
  BUFFER_HANDLE buffer = nullptr;
  CHECK(DSAllocAndAnnounceBuffer(session.stream, kImageBytes, &mark, &buffer) ==
        GC_ERR_SUCCESS);
  BUFFER_HANDLE same = nullptr;
  CHECK(DSGetBufferID(session.stream, 0, &same) == GC_ERR_SUCCESS);
  CHECK(same == buffer);
  CHECK(DSGetBufferID(session.stream, 1, &same) == GC_ERR_INVALID_INDEX);

  const auto queued = [&] {
    return info<bool8_t>([&](auto... out) {
      return DSGetBufferInfo(session.stream, buffer, BUFFER_INFO_IS_QUEUED,
                             out...);
    });
  };
  CHECK(DSQueueBuffer(session.stream, buffer) == GC_ERR_SUCCESS);
  CHECK(queued() != 0);
  CHECK(DSRevokeBuffer(session.stream, buffer, nullptr, nullptr) ==
        GC_ERR_BUSY);
  CHECK(DSFlushQueue(session.stream, ACQ_QUEUE_ALL_DISCARD) == GC_ERR_SUCCESS);
  CHECK(queued() == 0);

  void* memory = &mark;
  void* user_pointer = nullptr;
  CHECK(DSRevokeBuffer(session.stream, buffer, &memory, &user_pointer) ==
        GC_ERR_SUCCESS);
  CHECK(memory == nullptr);
  CHECK(user_pointer == &mark);
}

void test_images_arrive() {
  const Session session;
  BUFFER_HANDLE buffer = nullptr;
  CHECK(DSAllocAndAnnounceBuffer(session.stream, kImageBytes, nullptr,
                                 &buffer) == GC_ERR_SUCCESS);
  CHECK(DSQueueBuffer(session.stream, buffer) == GC_ERR_SUCCESS);
  CHECK(DSStartAcquisition(session.stream, ACQ_START_FLAGS_DEFAULT, 2) ==
        GC_ERR_SUCCESS);
  // The camera has not started yet.
  CHECK(session.wait(0) == GC_ERR_TIMEOUT);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  for (std::uint64_t number = 1; number <= 2; ++number) {
    CHECK(session.wait(0) == GC_ERR_SUCCESS);
    CHECK(number == info<std::uint64_t>([&](auto... out) {
            return EventGetInfo(session.event, EVENT_NUM_FIRED, out...);
          }));
    CHECK(session.wait(0) == GC_ERR_TIMEOUT);  // no buffer in the queue
    CHECK(DSQueueBuffer(session.stream, buffer) == GC_ERR_SUCCESS);
  }
  CHECK(session.wait(0) == GC_ERR_TIMEOUT);  // only two images were wanted
  CHECK(2 == info<std::uint64_t>([&](auto... out) {
          return DSGetInfo(session.stream, STREAM_INFO_NUM_DELIVERED, out...);
        }));
  CHECK(EventFlush(session.event) == GC_ERR_SUCCESS);
  CHECK(DSStopAcquisition(session.stream, ACQ_STOP_FLAGS_DEFAULT) ==
        GC_ERR_SUCCESS);
}

void test_size_of_images() {
  const Session session;
  CHECK(session.write(Register::kWidth, 63) == GC_ERR_INVALID_VALUE);
  CHECK(session.write(Register::kWidth, 64) == GC_ERR_SUCCESS);
  CHECK(session.write(Register::kHeight, 66) == GC_ERR_SUCCESS);
  constexpr std::size_t kSmallImageBytes = std::size_t{64} * 66;
  CHECK(kSmallImageBytes == info<std::size_t>([&](auto... out) {
          return DSGetInfo(session.stream, STREAM_INFO_PAYLOAD_SIZE, out...);
        }));

  BUFFER_HANDLE buffer = nullptr;
  CHECK(DSAllocAndAnnounceBuffer(session.stream, kSmallImageBytes, nullptr,
                                 &buffer) == GC_ERR_SUCCESS);
  CHECK(DSQueueBuffer(session.stream, buffer) == GC_ERR_SUCCESS);
  CHECK(DSStartAcquisition(session.stream, ACQ_START_FLAGS_DEFAULT,
                           GENTL_INFINITE) == GC_ERR_SUCCESS);
  // The camera has not started, but a larger image would not fit any more.
  CHECK(session.write(Register::kWidth, 72) == GC_ERR_ACCESS_DENIED);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  CHECK(session.wait(0) == GC_ERR_SUCCESS);
  CHECK(session.write(Register::kAcquisitionStop, 1) == GC_ERR_SUCCESS);
  CHECK(session.write(Register::kWidth, 72) == GC_ERR_ACCESS_DENIED);
  CHECK(DSStopAcquisition(session.stream, ACQ_STOP_FLAGS_DEFAULT) ==
        GC_ERR_SUCCESS);
  CHECK(session.write(Register::kWidth, 72) == GC_ERR_SUCCESS);

  // The image in the buffer is still the small one.
  const auto image_size = [&](BUFFER_INFO_CMD command) {
    return info<std::size_t>([&](auto... out) {
      return DSGetBufferInfo(session.stream, buffer, command, out...);
    });
  };
  CHECK(image_size(BUFFER_INFO_WIDTH) == 64);
  CHECK(image_size(BUFFER_INFO_HEIGHT) == 66);
  CHECK(image_size(BUFFER_INFO_SIZE_FILLED) == kSmallImageBytes);
  CHECK(DSStartAcquisition(session.stream, ACQ_START_FLAGS_DEFAULT,
                           GENTL_INFINITE) == GC_ERR_BUFFER_TOO_SMALL);
  // An acquisition that was refused locks nothing.
  CHECK(session.write(Register::kWidth, 64) == GC_ERR_SUCCESS);
}

void test_closing_the_stream_ends_the_acquisition() {
  const Session session;
  CHECK(DSStartAcquisition(session.stream, ACQ_START_FLAGS_DEFAULT,
                           GENTL_INFINITE) == GC_ERR_SUCCESS);
  CHECK(session.write(Register::kWidth, 64) == GC_ERR_ACCESS_DENIED);
  CHECK(DSClose(session.stream) == GC_ERR_SUCCESS);
  CHECK(session.write(Register::kWidth, 64) == GC_ERR_SUCCESS);
}

void test_one_image_is_dropped() {
  const With settings({Pace::kWait, {{10, FaultKind::kDrop}}});
  const Session session;
  BUFFER_HANDLE buffer = nullptr;
  CHECK(DSAllocAndAnnounceBuffer(session.stream, kImageBytes, nullptr,
                                 &buffer) == GC_ERR_SUCCESS);
  CHECK(DSStartAcquisition(session.stream, ACQ_START_FLAGS_DEFAULT,
                           GENTL_INFINITE) == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  const auto stream_count = [&](STREAM_INFO_CMD command) {
    return info<std::uint64_t>([&](auto... out) {
      return DSGetInfo(session.stream, command, out...);
    });
  };
  for (const std::uint64_t number : {1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 12}) {
    CHECK(DSQueueBuffer(session.stream, buffer) == GC_ERR_SUCCESS);
    CHECK(session.wait(0) == GC_ERR_SUCCESS);
    CHECK(number == info<std::uint64_t>([&](auto... out) {
            return DSGetBufferInfo(session.stream, buffer, BUFFER_INFO_FRAMEID,
                                   out...);
          }));
    CHECK(stream_count(STREAM_INFO_NUM_STARTED) == number);
  }
  CHECK(stream_count(STREAM_INFO_NUM_DELIVERED) == 11);
  // The application had a buffer ready, so this is not an underrun.
  CHECK(stream_count(STREAM_INFO_NUM_UNDERRUN) == 0);
}

void check_image(const Session& session, BUFFER_HANDLE buffer,
                 std::uint64_t number) {
  CHECK(session.number_in(buffer) == number);
  // 30 images in a second, to the nearest nanosecond.
  const std::uint64_t time_ns = (number * 1'000'000'000 + 15) / 30;
  CHECK(session.about<std::uint64_t>(buffer, BUFFER_INFO_TIMESTAMP_NS) ==
        time_ns);
  CHECK(session.about<std::uint64_t>(buffer, BUFFER_INFO_TIMESTAMP) == time_ns);
  CHECK(session.about<std::size_t>(buffer, BUFFER_INFO_WIDTH) == 640);
  CHECK(session.about<std::size_t>(buffer, BUFFER_INFO_HEIGHT) == 480);
  CHECK(session.about<std::uint64_t>(buffer, BUFFER_INFO_PIXELFORMAT) ==
        0x01080001);  // Mono8
  CHECK(session.about<std::size_t>(buffer, BUFFER_INFO_SIZE_FILLED) ==
        kImageBytes);
  CHECK(session.about<bool8_t>(buffer, BUFFER_INFO_IS_INCOMPLETE) == 0);

  std::vector<std::uint8_t> row(640);
  for (std::size_t x = 0; x < row.size(); ++x) {
    row[x] = static_cast<std::uint8_t>((x + number) % 256);
  }
  const auto* pixels = static_cast<const std::uint8_t*>(
      session.about<void*>(buffer, BUFFER_INFO_BASE));
  for (std::size_t y = 0; y < 480; ++y) {
    CHECK(std::equal(row.begin(), row.end(), pixels + y * row.size()));
  }
}

// Receives this many images with one buffer, and returns their numbers.
std::vector<std::uint64_t> receive_numbers(const Session& session, int count) {
  std::vector<std::uint64_t> numbers(static_cast<std::size_t>(count));
  for (std::uint64_t& number : numbers) {
    number = session.receive_number();
  }
  return numbers;
}

std::string content(const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(file), {}};
}

void test_failures_and_their_log() {
  using Numbers = std::vector<std::uint64_t>;
  const std::filesystem::path path = "gentl_test.jsonl";
  const With settings({Pace::kWait,
                       {{1, FaultKind::kDrop},
                        {4, FaultKind::kDrop},
                        {5, FaultKind::kDrop},
                        {7, FaultKind::kDrop, 0, 2},
                        {8, FaultKind::kIncomplete, 0.5, 0}}});
  CHECK(Producer::instance().log.open(path));
  const Session session;
  session.add_buffers(1);
  for (const Numbers& expected :
       {Numbers{2, 3, 6, 7, 8, 9}, Numbers{2, 3, 6, 8, 9}}) {
    CHECK(session.start_stream() == GC_ERR_SUCCESS);
    CHECK(session.start_camera() == GC_ERR_SUCCESS);
    CHECK(receive_numbers(session, static_cast<int>(expected.size())) ==
          expected);
    CHECK(session.count(STREAM_INFO_NUM_UNDERRUN) == 0);
    CHECK(session.write(Register::kAcquisitionStop, 1) == GC_ERR_SUCCESS);
    CHECK(session.stop_stream() == GC_ERR_SUCCESS);
  }
  CHECK(content(path) ==
        R"({"format": 1, "start": 1, "frame": 1, "kind": "drop"}
{"format": 1, "start": 1, "frame": 4, "kind": "drop"}
{"format": 1, "start": 1, "frame": 5, "kind": "drop"}
{"format": 1, "start": 1, "frame": 8, "kind": "incomplete", "filled": 0.5}
{"format": 1, "start": 2, "frame": 1, "kind": "drop"}
{"format": 1, "start": 2, "frame": 4, "kind": "drop"}
{"format": 1, "start": 2, "frame": 5, "kind": "drop"}
{"format": 1, "start": 2, "frame": 7, "kind": "drop"}
{"format": 1, "start": 2, "frame": 8, "kind": "incomplete", "filled": 0.5}
)");
  Producer::instance().log.close();
  CHECK(std::filesystem::remove(path));
}

// An application may use the library twice, like Harvester does.
void test_the_log_goes_on_after_the_library_closes() {
  const std::filesystem::path path = "gentl_test_twice.jsonl";
  Settings one_drop{Pace::kWait, {{1, FaultKind::kDrop}}};
  one_drop.log = path;
  const With settings(one_drop);
  for (int run = 0; run < 2; ++run) {
    const Session session;
    session.add_buffers(1);
    CHECK(session.start_stream() == GC_ERR_SUCCESS);
    CHECK(session.start_camera() == GC_ERR_SUCCESS);
    CHECK(receive_numbers(session, 1) == std::vector<std::uint64_t>{2});
  }
  CHECK(content(path) ==
        R"({"format": 1, "start": 1, "frame": 1, "kind": "drop"}
{"format": 1, "start": 2, "frame": 1, "kind": "drop"}
)");
  CHECK(std::filesystem::remove(path));
}

void test_an_incomplete_image() {
  const With settings({Pace::kWait, {{2, FaultKind::kIncomplete, 0.3, 0}}});
  constexpr std::size_t kFilled = 92160;  // 0.3 of the image
  const Session session;
  session.add_buffers(1);
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  // The buffer is the same each time, so the zeros cannot be left over.
  const std::uint64_t first = session.receive_number();
  CHECK(first == 1);

  BUFFER_HANDLE buffer = session.receive();
  CHECK(session.number_in(buffer) == 2);
  CHECK(session.about<bool8_t>(buffer, BUFFER_INFO_IS_INCOMPLETE) == 1);
  CHECK(session.about<std::size_t>(buffer, BUFFER_INFO_SIZE_FILLED) == kFilled);
  CHECK(session.about<std::size_t>(buffer, BUFFER_INFO_DATA_SIZE) ==
        kImageBytes);
  CHECK(session.about<std::size_t>(buffer, BUFFER_INFO_HEIGHT) == 480);
  const auto* const pixels = static_cast<const std::uint8_t*>(
      session.about<void*>(buffer, BUFFER_INFO_BASE));
  for (std::size_t i = 0; i < kImageBytes; ++i) {
    const std::size_t whole = (i % 640 + 2) % 256;
    CHECK(pixels[i] == (i < kFilled ? whole : 0));
  }

  CHECK(DSQueueBuffer(session.stream, buffer) == GC_ERR_SUCCESS);
  check_image(session, session.receive(), 3);
}

void test_an_image_without_a_buffer_has_no_failure() {
  const With settings({Pace::kRealtime, {{2, FaultKind::kIncomplete, 0.5, 0}}},
                      test_clock);
  const std::filesystem::path path = "gentl_test.jsonl";
  CHECK(Producer::instance().log.open(path));
  const Session session;
  session.add_buffers(1);
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  move_clock_past(test_clock_ns, 2);
  CHECK(session.count(STREAM_INFO_NUM_UNDERRUN) == 1);
  // The log has only what happened.
  CHECK(content(path).empty());
  Producer::instance().log.close();
  CHECK(std::filesystem::remove(path));
}

void test_a_thousand_images() {
  const With settings({Pace::kWait, {}});
  const Session session;
  session.add_buffers(3);
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  for (std::uint64_t number = 1; number <= 1000; ++number) {
    BUFFER_HANDLE buffer = session.receive();
    check_image(session, buffer, number);
    CHECK(DSQueueBuffer(session.stream, buffer) == GC_ERR_SUCCESS);
  }
  CHECK(session.count(STREAM_INFO_NUM_DELIVERED) == 1000);
  CHECK(session.count(STREAM_INFO_NUM_UNDERRUN) == 0);
}

void test_each_start_begins_with_the_first_image() {
  const With settings({Pace::kWait, {}});
  const Session session;
  session.add_buffers(2);
  for (int i = 0; i < 10; ++i) {
    CHECK(session.start_stream() == GC_ERR_SUCCESS);
    CHECK(session.start_camera() == GC_ERR_SUCCESS);
    for (std::uint64_t number = 1; number <= 3; ++number) {
      BUFFER_HANDLE buffer = session.receive();
      check_image(session, buffer, number);
      CHECK(DSQueueBuffer(session.stream, buffer) == GC_ERR_SUCCESS);
    }
    CHECK(session.write(Register::kAcquisitionStop, 1) == GC_ERR_SUCCESS);
    CHECK(session.wait(0) == GC_ERR_TIMEOUT);
    // Also when only the camera stops, and the stream goes on.
    CHECK(session.start_camera() == GC_ERR_SUCCESS);
    CHECK(session.receive_number() == 1);
    // A second command to start changes nothing.
    CHECK(session.start_camera() == GC_ERR_SUCCESS);
    CHECK(session.receive_number() == 2);
    CHECK(session.write(Register::kAcquisitionStop, 1) == GC_ERR_SUCCESS);
    CHECK(session.stop_stream() == GC_ERR_SUCCESS);
  }
}

void test_realtime_follows_the_clock() {
  const With settings({Pace::kRealtime, {}}, test_clock);
  const Session session;
  session.add_buffers(2);
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  move_clock_past(0, 100);  // before the camera starts, no time counts
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  const std::uint64_t start = test_clock_ns;

  CHECK(session.wait(0) == GC_ERR_TIMEOUT);
  test_clock_ns = start + 33'333'332;
  CHECK(session.wait(0) == GC_ERR_TIMEOUT);
  test_clock_ns = start + 33'333'333;
  BUFFER_HANDLE first = session.receive();
  check_image(session, first, 1);
  CHECK(session.wait(0) == GC_ERR_TIMEOUT);
  CHECK(DSQueueBuffer(session.stream, first) == GC_ERR_SUCCESS);

  // However late the application asks, the times are those of the camera.
  move_clock_past(start, 3);
  CHECK(session.waiting_images() == 2);
  check_image(session, session.receive(), 2);
  check_image(session, session.receive(), 3);
  CHECK(session.count(STREAM_INFO_NUM_UNDERRUN) == 0);
}

void test_realtime_loses_images_without_a_buffer() {
  const With settings({Pace::kRealtime, {{4, FaultKind::kDrop}}}, test_clock);
  const Session session;
  session.add_buffers(2);
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  const std::uint64_t start = test_clock_ns;

  // 1 and 2 take the buffers. 3, 5, and 6 find none, and 4 is the failure
  // that the settings ask for, so it counts as something else.
  move_clock_past(start, 6);
  CHECK(session.waiting_images() == 2);
  CHECK(session.count(STREAM_INFO_NUM_UNDERRUN) == 3);
  CHECK(session.count(STREAM_INFO_NUM_STARTED) == 6);
  CHECK(session.count(STREAM_INFO_NUM_DELIVERED) == 0);
  CHECK(session.receive_number() == 1);
  CHECK(session.receive_number() == 2);
  CHECK(session.count(STREAM_INFO_NUM_DELIVERED) == 2);
  CHECK(session.wait(0) == GC_ERR_TIMEOUT);

  // A buffer comes back too late for 7.
  BUFFER_HANDLE buffer = nullptr;
  move_clock_past(start, 7);
  buffer = session.receive();
  CHECK(session.number_in(buffer) == 7);
  move_clock_past(start, 9);
  CHECK(DSQueueBuffer(session.stream, buffer) == GC_ERR_SUCCESS);
  CHECK(session.count(STREAM_INFO_NUM_UNDERRUN) == 4);
  move_clock_past(start, 10);
  CHECK(session.receive_number() == 8);
  CHECK(session.receive_number() == 10);

  // The counts begin again too.
  CHECK(session.stop_stream() == GC_ERR_SUCCESS);
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  CHECK(session.count(STREAM_INFO_NUM_UNDERRUN) == 0);
  CHECK(session.count(STREAM_INFO_NUM_STARTED) == 0);
}

void test_realtime_makes_no_more_images_than_wanted() {
  const With settings({Pace::kRealtime, {}}, test_clock);
  const Session session;
  session.add_buffers(3);
  CHECK(session.start_stream(2) == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  move_clock_past(test_clock_ns, 9);
  CHECK(session.waiting_images() == 2);
  CHECK(session.count(STREAM_INFO_NUM_UNDERRUN) == 0);
}

void test_images_that_wait_for_the_application() {
  const With settings({Pace::kRealtime, {}}, test_clock);
  const Session session;
  session.add_buffers(3);
  const auto make_two = [&] {
    CHECK(session.start_stream() == GC_ERR_SUCCESS);
    CHECK(session.start_camera() == GC_ERR_SUCCESS);
    move_clock_past(test_clock_ns, 2);
    CHECK(session.waiting_images() == 2);
    CHECK(session.write(Register::kAcquisitionStop, 1) == GC_ERR_SUCCESS);
    CHECK(session.stop_stream() == GC_ERR_SUCCESS);
  };
  const auto queued = [&] {
    return info<std::size_t>([&](auto... out) {
      return DSGetInfo(session.stream, STREAM_INFO_NUM_QUEUED, out...);
    });
  };

  // They stay after the end, and their buffers cannot go before them.
  make_two();
  CHECK(session.waiting_images() == 2);
  CHECK(queued() == 1);
  BUFFER_HANDLE first = session.receive();
  CHECK(session.number_in(first) == 1);
  std::size_t busy = 0;
  for (std::uint32_t i = 0; i < 3; ++i) {
    BUFFER_HANDLE buffer = nullptr;
    CHECK(DSGetBufferID(session.stream, i, &buffer) == GC_ERR_SUCCESS);
    if (buffer != first) {
      CHECK(DSRevokeBuffer(session.stream, buffer, nullptr, nullptr) ==
            GC_ERR_BUSY);
      ++busy;
    }
  }
  CHECK(busy == 2);

  // Only the buffer that the application has goes back.
  CHECK(DSFlushQueue(session.stream, ACQ_QUEUE_UNQUEUED_TO_INPUT) ==
        GC_ERR_SUCCESS);
  CHECK(session.waiting_images() == 1);
  CHECK(queued() == 2);
  CHECK(DSFlushQueue(session.stream, ACQ_QUEUE_ALL_TO_INPUT) == GC_ERR_SUCCESS);
  CHECK(session.waiting_images() == 0);
  CHECK(queued() == 3);

  make_two();
  CHECK(DSFlushQueue(session.stream, ACQ_QUEUE_OUTPUT_DISCARD) ==
        GC_ERR_SUCCESS);
  CHECK(session.waiting_images() == 0);
  CHECK(queued() == 1);
  CHECK(DSFlushQueue(session.stream, ACQ_QUEUE_ALL_TO_INPUT) == GC_ERR_SUCCESS);

  make_two();
  CHECK(EventFlush(session.event) == GC_ERR_SUCCESS);
  CHECK(session.wait(0) == GC_ERR_TIMEOUT);
  CHECK(DSFlushQueue(session.stream, ACQ_QUEUE_ALL_TO_INPUT) == GC_ERR_SUCCESS);

  make_two();
  CHECK(DSFlushQueue(session.stream, ACQ_QUEUE_ALL_DISCARD) == GC_ERR_SUCCESS);
  CHECK(session.waiting_images() == 0);
  CHECK(queued() == 0);
  CHECK(DSRevokeBuffer(session.stream, first, nullptr, nullptr) ==
        GC_ERR_SUCCESS);
}

// With the real clock, so only for what holds on a slow computer too.
void test_realtime_waits() {
  const With settings({Pace::kRealtime, {}});
  const Session session;
  session.add_buffers(3);
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  const auto start = std::chrono::steady_clock::now();
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  check_image(session, session.receive(GENTL_INFINITE), 1);
  check_image(session, session.receive(60'000), 2);
  CHECK(std::chrono::steady_clock::now() - start >=
        std::chrono::nanoseconds(66'666'667));

  CHECK(session.write(Register::kAcquisitionStop, 1) == GC_ERR_SUCCESS);
  CHECK(DSFlushQueue(session.stream, ACQ_QUEUE_ALL_DISCARD) == GC_ERR_SUCCESS);
  CHECK(session.wait(1) == GC_ERR_TIMEOUT);
}

void test_close_one_by_one() {
  const Session session;
  CHECK(GCUnregisterEvent(session.stream, EVENT_NEW_BUFFER) == GC_ERR_SUCCESS);
  CHECK(session.wait(0) == GC_ERR_INVALID_HANDLE);
  CHECK(DSClose(session.stream) == GC_ERR_SUCCESS);
  CHECK(DevClose(session.device) == GC_ERR_SUCCESS);
  CHECK(IFClose(session.interface_handle) == GC_ERR_SUCCESS);
  CHECK(TLClose(session.system) == GC_ERR_SUCCESS);
  CHECK(TLClose(session.system) == GC_ERR_INVALID_HANDLE);
}

void test_missing_functions() {
  const Session session;
  CHECK(GCGetPortURL(nullptr, nullptr, nullptr) == GC_ERR_NOT_IMPLEMENTED);
  CHECK(GCReadPortStacked(nullptr, nullptr, nullptr) == GC_ERR_NOT_IMPLEMENTED);
  CHECK(GCWritePortStacked(nullptr, nullptr, nullptr) ==
        GC_ERR_NOT_IMPLEMENTED);
  CHECK(EventGetDataInfo(nullptr, nullptr, 0, EVENT_DATA_ID, nullptr, nullptr,
                         nullptr) == GC_ERR_NOT_IMPLEMENTED);
  CHECK(IFGetParentTL(nullptr, nullptr) == GC_ERR_NOT_IMPLEMENTED);
  CHECK(DevGetParentIF(nullptr, nullptr) == GC_ERR_NOT_IMPLEMENTED);
  CHECK(DSGetParentDev(nullptr, nullptr) == GC_ERR_NOT_IMPLEMENTED);
  CHECK(DSGetBufferChunkData(nullptr, nullptr, nullptr, nullptr) ==
        GC_ERR_NOT_IMPLEMENTED);
  CHECK(DSGetNumBufferParts(nullptr, nullptr, nullptr) ==
        GC_ERR_NOT_IMPLEMENTED);
  CHECK(DSGetBufferPartInfo(nullptr, nullptr, 0, 0, nullptr, nullptr,
                            nullptr) == GC_ERR_NOT_IMPLEMENTED);
  CHECK(DSAnnounceCompositeBuffer(nullptr, 0, nullptr, nullptr, nullptr,
                                  nullptr) == GC_ERR_NOT_IMPLEMENTED);
  CHECK(DSGetBufferInfoStacked(nullptr, nullptr, nullptr, 0) ==
        GC_ERR_NOT_IMPLEMENTED);
  CHECK(DSGetBufferPartInfoStacked(nullptr, nullptr, nullptr, 0) ==
        GC_ERR_NOT_IMPLEMENTED);
  CHECK(DSGetNumFlows(nullptr, nullptr) == GC_ERR_NOT_IMPLEMENTED);
  CHECK(DSGetFlowInfo(nullptr, 0, 0, nullptr, nullptr, nullptr) ==
        GC_ERR_NOT_IMPLEMENTED);
  CHECK(DSGetNumBufferSegments(nullptr, nullptr, nullptr) ==
        GC_ERR_NOT_IMPLEMENTED);
  CHECK(DSGetBufferSegmentInfo(nullptr, nullptr, 0, 0, nullptr, nullptr,
                               nullptr) == GC_ERR_NOT_IMPLEMENTED);
}

void test_small_buffer_is_refused() {
  const Session session;
  std::vector<std::uint8_t> memory(kImageBytes - 1);
  BUFFER_HANDLE buffer = nullptr;
  CHECK(DSAnnounceBuffer(session.stream, memory.data(), memory.size(), nullptr,
                         &buffer) == GC_ERR_SUCCESS);
  CHECK(DSStartAcquisition(session.stream, ACQ_START_FLAGS_DEFAULT,
                           GENTL_INFINITE) == GC_ERR_BUFFER_TOO_SMALL);
}

void test_waiting_ends() {
  const Session session;
  CHECK(session.wait(1) == GC_ERR_TIMEOUT);

  GC_ERROR killed = GC_ERR_SUCCESS;
  std::thread waiting([&] { killed = session.wait(GENTL_INFINITE); });
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  CHECK(EventKill(session.event) == GC_ERR_SUCCESS);
  waiting.join();
  CHECK(killed == GC_ERR_ABORT);
  CHECK(session.wait(1) == GC_ERR_TIMEOUT);

  GC_ERROR closed = GC_ERR_SUCCESS;
  std::thread waiting_again([&] { closed = session.wait(GENTL_INFINITE); });
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  CHECK(DSClose(session.stream) == GC_ERR_SUCCESS);
  waiting_again.join();
  // The wait may also begin only after the stream is closed.
  CHECK(closed == GC_ERR_ABORT || closed == GC_ERR_INVALID_HANDLE);
}

// Set by the clock below, which only the thread that waits can reach.
std::atomic<bool> has_begun_to_wait{false};
thread_local bool is_the_one_that_waits = false;

// Stands still, so that no image ever comes. The producer reads the clock with
// its lock held. Another thread that sees the flag therefore gets the lock only
// when the wait has begun.
std::uint64_t clock_that_sees_the_wait() {
  if (is_the_one_that_waits) {
    has_begun_to_wait = true;
  }
  return 0;
}

// The call has to end, although an event is registered again so soon after that
// the thread finds one when it wakes up.
template <typename Replace>
void check_the_wait_ends(Session& session, Replace&& replace_event) {
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  has_begun_to_wait = false;
  std::future<GC_ERROR> waiting =
      std::async(std::launch::async, [event = session.event] {
        is_the_one_that_waits = true;
        EVENT_NEW_BUFFER_DATA data = {};
        std::size_t size = sizeof data;
        return EventGetData(event, &data, &size, GENTL_INFINITE);
      });
  while (!has_begun_to_wait) {
    std::this_thread::yield();
  }
  replace_event();
  const bool ended =
      waiting.wait_for(std::chrono::seconds(10)) == std::future_status::ready;
  if (!ended) {
    EventKill(session.event);  // or the test would never end
  }
  CHECK(waiting.get() == GC_ERR_ABORT);
  CHECK(ended);
  CHECK(session.write(Register::kAcquisitionStop, 1) == GC_ERR_SUCCESS);
}

// Which thread comes first is up to the computer, so each is done many times.
void test_waiting_ends_when_the_event_is_replaced() {
  const With settings({Pace::kRealtime, {}}, clock_that_sees_the_wait);
  Session session;
  for (int i = 0; i < 200; ++i) {
    check_the_wait_ends(session, [&] {
      CHECK(GCUnregisterEvent(session.stream, EVENT_NEW_BUFFER) ==
            GC_ERR_SUCCESS);
      CHECK(GCRegisterEvent(session.stream, EVENT_NEW_BUFFER, &session.event) ==
            GC_ERR_SUCCESS);
    });
    CHECK(session.stop_stream() == GC_ERR_SUCCESS);
  }
  const std::string id = first_id([&](char* text, size_t* size) {
    return DevGetDataStreamID(session.device, 0, text, size);
  });
  for (int i = 0; i < 200; ++i) {
    check_the_wait_ends(session, [&] {
      CHECK(DSClose(session.stream) == GC_ERR_SUCCESS);
      CHECK(DevOpenDataStream(session.device, id.c_str(), &session.stream) ==
            GC_ERR_SUCCESS);
      CHECK(GCRegisterEvent(session.stream, EVENT_NEW_BUFFER, &session.event) ==
            GC_ERR_SUCCESS);
    });
  }
}

// The numbers of the condition of issue 8, with the real clock.
void test_a_stall_begins_with_the_wait() {
  const With settings({Pace::kWait, {{2, FaultKind::kStall, 0, 0, 1500}}});
  const Session session;
  session.add_buffers(2);
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  check_image(session, session.receive(), 1);
  // The work of the application on the first image.
  std::this_thread::sleep_for(std::chrono::milliseconds(600));

  const auto start = std::chrono::steady_clock::now();
  CHECK(session.wait(1000) == GC_ERR_TIMEOUT);
  CHECK(session.number_in(session.receive(1000)) == 2);
  CHECK(std::chrono::steady_clock::now() - start >=
        std::chrono::milliseconds(1500));
}

void test_a_stall_as_long_as_the_wait_is_no_timeout() {
  const With settings({Pace::kWait, {{1, FaultKind::kStall, 0, 0, 20}}});
  const Session session;
  session.add_buffers(1);
  for (int i = 0; i < 10; ++i) {
    CHECK(session.start_stream() == GC_ERR_SUCCESS);
    CHECK(session.start_camera() == GC_ERR_SUCCESS);
    BUFFER_HANDLE buffer = session.receive(20);
    CHECK(session.number_in(buffer) == 1);
    CHECK(DSQueueBuffer(session.stream, buffer) == GC_ERR_SUCCESS);
    CHECK(session.write(Register::kAcquisitionStop, 1) == GC_ERR_SUCCESS);
    CHECK(session.stop_stream() == GC_ERR_SUCCESS);
  }
}

std::uint64_t time_in(const Session& session, BUFFER_HANDLE buffer) {
  return session.about<std::uint64_t>(buffer, BUFFER_INFO_TIMESTAMP_NS);
}

void test_wait_goes_on_after_a_stall() {
  const With settings({Pace::kWait,
                       {{3, FaultKind::kDrop},
                        {4, FaultKind::kStall, 0, 0, 1500},
                        {5, FaultKind::kStall, 0, 0, 500}}},
                      test_clock);
  const std::filesystem::path path = "gentl_test.jsonl";
  CHECK(Producer::instance().log.open(path));
  const Session session;
  session.add_buffers(6);
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  // Only the images before the stall come without waiting.
  CHECK(session.waiting_images() == 2);
  CHECK(session.receive_number() == 1);
  CHECK(session.receive_number() == 2);
  // However long the application works, nothing begins before it asks again.
  test_clock_ns += 60'000'000'000;
  CHECK(content(path).empty());

  CHECK(session.waiting_images() == 0);
  CHECK(content(path) ==
        R"({"format": 1, "start": 1, "frame": 3, "kind": "drop"}
{"format": 1, "start": 1, "frame": 4, "kind": "stall", "ms": 1500}
)");
  test_clock_ns += 1'499'999'999;
  CHECK(session.wait(0) == GC_ERR_TIMEOUT);
  test_clock_ns += 1;
  CHECK(session.waiting_images() == 1);
  BUFFER_HANDLE buffer = session.receive(0);
  CHECK(session.number_in(buffer) == 4);
  CHECK(time_in(session, buffer) == 1'633'333'333U);

  CHECK(session.wait(0) == GC_ERR_TIMEOUT);
  test_clock_ns += 500'000'000;
  buffer = session.receive(0);
  CHECK(session.number_in(buffer) == 5);
  CHECK(time_in(session, buffer) == 2'166'666'667U);
  // The stalls are over.
  buffer = session.receive(0);
  CHECK(session.number_in(buffer) == 6);
  CHECK(time_in(session, buffer) == 2'200'000'000U);
  Producer::instance().log.close();
  CHECK(std::filesystem::remove(path));
}

void test_realtime_goes_on_after_a_stall() {
  const With settings({Pace::kRealtime, {{3, FaultKind::kStall, 0, 0, 1000}}},
                      test_clock);
  const Session session;
  session.add_buffers(5);
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  const std::uint64_t start = test_clock_ns;
  // The stall counts from the time of the image, although nobody asked then.
  test_clock_ns = start + 1'099'999'999;
  CHECK(session.count(STREAM_INFO_NUM_STARTED) == 2);
  CHECK(session.waiting_images() == 2);
  test_clock_ns = start + 1'100'000'000;
  CHECK(session.waiting_images() == 3);
  move_clock_past(start + 1'000'000'000, 4);
  CHECK(session.waiting_images() == 4);
  CHECK(session.count(STREAM_INFO_NUM_UNDERRUN) == 0);
  CHECK(session.receive_number() == 1);
  CHECK(session.receive_number() == 2);
  BUFFER_HANDLE third = session.receive();
  CHECK(session.number_in(third) == 3);
  CHECK(time_in(session, third) == 1'100'000'000);
  CHECK(session.receive_number() == 4);
}

// The acquisition ends in a stall of 10 seconds, with a call that waits.
void test_the_acquisition_ends_in_a_stall(Pace pace) {
  const With settings({pace, {{1, FaultKind::kStall, 0, 0, 10'000}}});
  const Session session;
  session.add_buffers(1);
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  GC_ERROR result = GC_ERR_SUCCESS;
  std::thread waiting([&] { result = session.wait(GENTL_INFINITE); });
  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  const auto start = std::chrono::steady_clock::now();
  CHECK(session.write(Register::kAcquisitionStop, 1) == GC_ERR_SUCCESS);
  CHECK(session.stop_stream() == GC_ERR_SUCCESS);
  CHECK(EventKill(session.event) == GC_ERR_SUCCESS);
  waiting.join();
  CHECK(result == GC_ERR_ABORT);
  CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(1));

  // Nothing of the stall is left, and the next start has its own.
  CHECK(session.wait(1) == GC_ERR_TIMEOUT);
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  CHECK(session.wait(50) == GC_ERR_TIMEOUT);
}

// What an application does after a disconnect, before it opens the camera
// again.
void close_after_disconnect(const Session& session) {
  CHECK(session.write(Register::kAcquisitionStop, 1) == GC_ERR_IO);
  CHECK(session.stop_stream() == GC_ERR_SUCCESS);
  CHECK(EventFlush(session.event) == GC_ERR_SUCCESS);
  CHECK(DSFlushQueue(session.stream, ACQ_QUEUE_ALL_DISCARD) == GC_ERR_SUCCESS);
  CHECK(GCUnregisterEvent(session.stream, EVENT_NEW_BUFFER) == GC_ERR_SUCCESS);
  BUFFER_HANDLE buffer = nullptr;
  while (DSGetBufferID(session.stream, 0, &buffer) == GC_ERR_SUCCESS) {
    CHECK(DSRevokeBuffer(session.stream, buffer, nullptr, nullptr) ==
          GC_ERR_SUCCESS);
  }
  CHECK(DSClose(session.stream) == GC_ERR_SUCCESS);
  // The camera is what does not answer, so a new stream changes nothing.
  CHECK(session.read_width() == GC_ERR_IO);
  CHECK(DevClose(session.device) == GC_ERR_SUCCESS);
}

// The condition of issue 9: only the first acquisition ends in a disconnect.
void test_a_disconnect_and_opening_again() {
  const With settings(
      {Pace::kWait,
       {{4, FaultKind::kDrop, 0, 1}, {5, FaultKind::kDisconnect, 0, 1}}});
  const std::filesystem::path path = "gentl_test.jsonl";
  CHECK(Producer::instance().log.open(path));
  Session session;
  session.add_buffers(8);
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  CHECK(session.waiting_images() == 3);
  CHECK(receive_numbers(session, 3) == std::vector<std::uint64_t>({1, 2, 3}));
  // It begins when the application asks for the next image, as a stall does.
  CHECK(session.read_width() == GC_ERR_SUCCESS);
  CHECK(session.wait(GENTL_INFINITE) == GC_ERR_IO);
  CHECK(session.wait(0) == GC_ERR_IO);
  CHECK(session.waiting_images() == 0);
  CHECK(session.read_width() == GC_ERR_IO);
  CHECK(session.write(Register::kWidth, 320) == GC_ERR_IO);
  close_after_disconnect(session);

  session.open_camera();
  session.add_buffers(8);
  CHECK(session.start_stream(1000) == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  for (std::uint64_t number = 1; number <= 1000; ++number) {
    CHECK(session.receive_number() == number);
  }
  CHECK(content(path) ==
        R"({"format": 1, "start": 1, "frame": 4, "kind": "drop"}
{"format": 1, "start": 1, "frame": 5, "kind": "disconnect"}
)");
  Producer::instance().log.close();
  CHECK(std::filesystem::remove(path));
}

void test_a_disconnect_comes_at_each_start() {
  const With settings({Pace::kWait, {{2, FaultKind::kDisconnect}}});
  Session session;
  for (int i = 0; i < 2; ++i) {
    session.add_buffers(2);
    CHECK(session.start_stream() == GC_ERR_SUCCESS);
    CHECK(session.start_camera() == GC_ERR_SUCCESS);
    CHECK(session.receive_number() == 1);
    CHECK(session.wait(0) == GC_ERR_IO);
    // Without opening the camera again, no acquisition begins.
    CHECK(session.stop_stream() == GC_ERR_SUCCESS);
    CHECK(session.start_stream() == GC_ERR_SUCCESS);
    CHECK(session.start_camera() == GC_ERR_IO);
    CHECK(session.wait(0) == GC_ERR_IO);
    close_after_disconnect(session);
    session.open_camera();
  }
  CHECK(Producer::instance().starts == 2);
}

// The images that wait for the application still arrive.
void test_realtime_delivers_the_images_before_a_disconnect() {
  const With settings({Pace::kRealtime, {{3, FaultKind::kDisconnect}}},
                      test_clock);
  Session session;
  session.add_buffers(5);
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  move_clock_past(test_clock_ns, 10);
  CHECK(session.waiting_images() == 2);
  CHECK(session.receive_number() == 1);
  CHECK(session.read_width() == GC_ERR_SUCCESS);
  CHECK(session.receive_number() == 2);
  CHECK(session.read_width() == GC_ERR_IO);
  CHECK(session.wait(0) == GC_ERR_IO);
  CHECK(session.count(STREAM_INFO_NUM_UNDERRUN) == 0);
  close_after_disconnect(session);
}

void test_a_disconnect_ends_a_wait() {
  const With settings({Pace::kRealtime, {{3, FaultKind::kDisconnect}}});
  const Session session;
  session.add_buffers(3);
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  const auto start = std::chrono::steady_clock::now();
  CHECK(session.number_in(session.receive(10'000)) == 1);
  CHECK(session.number_in(session.receive(10'000)) == 2);
  CHECK(session.wait(10'000) == GC_ERR_IO);
  CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(5));
}

// Everything that an application can see of an image: the number, the time,
// what is missing, and a checksum of all pixels.
std::string describe(const Session& session, BUFFER_HANDLE buffer) {
  const auto* const pixels = static_cast<const std::uint8_t*>(
      session.about<void*>(buffer, BUFFER_INFO_BASE));
  std::uint64_t checksum = 14'695'981'039'346'656'037U;  // FNV-1a
  for (std::size_t i = 0; i < kImageBytes; ++i) {
    checksum = (checksum ^ pixels[i]) * 1'099'511'628'211U;
  }
  std::string text = std::to_string(session.number_in(buffer));
  for (const std::uint64_t value : {time_in(session, buffer),
                                    std::uint64_t{session.about<bool8_t>(
                                        buffer, BUFFER_INFO_IS_INCOMPLETE)},
                                    std::uint64_t{session.about<std::size_t>(
                                        buffer, BUFFER_INFO_SIZE_FILLED)},
                                    checksum}) {
    text += ' ' + std::to_string(value);
  }
  return text + '\n';
}

// Images 1 and 2 are still in the file, and image 3 is not.
void test_a_video_that_becomes_shorter(Pace pace) {
  const auto file =
      std::filesystem::temp_directory_path() / "camera_fault_lab_shorter.y4m";
  const std::string image =
      "FRAME\n" + std::string(std::size_t{256} * 256, 'a');
  const std::string start = "YUV4MPEG2 W256 H256 F30:1 Cmono\n";
  std::ofstream(file, std::ios::binary) << start << image << image << image;
  test_clock_ns = 0;
  const With settings({}, test_clock);
  Producer::instance().load_settings = [&] {
    Settings with_video{pace};
    with_video.camera.video = std::make_shared<fault_lab::Video>(file);
    return with_video;
  };
  {
    Session session;
    session.add_buffers(8);
    CHECK(session.start_stream() == GC_ERR_SUCCESS);
    CHECK(session.start_camera() == GC_ERR_SUCCESS);
    std::filesystem::resize_file(file, start.size() + 2 * image.size() + 100);
    move_clock_past(0, 5);
    CHECK(receive_numbers(session, 2) == std::vector<std::uint64_t>({1, 2}));
    CHECK(session.wait(GENTL_INFINITE) == GC_ERR_IO);
    CHECK(session.wait(0) == GC_ERR_IO);
    CHECK(session.waiting_images() == 0);
    CHECK(session.read_width() == GC_ERR_IO);
    close_after_disconnect(session);

    // Opening the camera again helps when the file is whole again.
    std::filesystem::resize_file(file, start.size() + 3 * image.size());
    session.open_camera();
    session.add_buffers(8);
    CHECK(session.start_stream() == GC_ERR_SUCCESS);
    CHECK(session.start_camera() == GC_ERR_SUCCESS);
    move_clock_past(test_clock_ns, 4);
    CHECK(receive_numbers(session, 4) ==
          std::vector<std::uint64_t>({1, 2, 3, 4}));
  }
  std::filesystem::remove(file);
}

struct Application {
  int buffers;
  std::chrono::milliseconds work;  // with each image
};

// The answers to an application that asks this many times for an image.
std::string answers_to(const Session& session, const Application& application,
                       int count) {
  session.add_buffers(application.buffers);
  CHECK(session.start_stream() == GC_ERR_SUCCESS);
  CHECK(session.start_camera() == GC_ERR_SUCCESS);
  std::string answers;
  for (int i = 0; i < count; ++i) {
    EVENT_NEW_BUFFER_DATA data = {};
    std::size_t size = sizeof data;
    const GC_ERROR result = EventGetData(session.event, &data, &size, 0);
    if (result == GC_ERR_TIMEOUT) {
      answers += "timeout\n";
      // As long as it takes, so that the number of timeouts is always one.
      CHECK(EventGetData(session.event, &data, &size, GENTL_INFINITE) ==
            GC_ERR_SUCCESS);
    } else if (result != GC_ERR_SUCCESS) {
      return answers + "error " + std::to_string(result) + '\n';
    }
    answers += describe(session, data.BufferHandle);
    std::this_thread::sleep_for(application.work);
    CHECK(DSQueueBuffer(session.stream, data.BufferHandle) == GC_ERR_SUCCESS);
  }
  return answers;
}

// Two acquisitions with all four failures, and then the log.
std::string record_of(const Application& application) {
  const With settings({Pace::kWait,
                       {{3, FaultKind::kDrop},
                        {5, FaultKind::kIncomplete, 0.5, 0},
                        {8, FaultKind::kStall, 0, 0, 100},
                        {12, FaultKind::kDisconnect, 0, 1}}});
  const std::filesystem::path path = "gentl_test.jsonl";
  CHECK(Producer::instance().log.open(path));
  Session session;
  std::string record = answers_to(session, application, 20);
  CHECK(DevClose(session.device) == GC_ERR_SUCCESS);
  session.open_camera();
  record += answers_to(session, application, 20);
  record += content(path);
  Producer::instance().log.close();
  CHECK(std::filesystem::remove(path));
  return record;
}

// The requirement QLT-01.
void test_ten_runs_are_the_same() {
  const std::string first = record_of({4, std::chrono::milliseconds(0)});
  // 10 images, a timeout, and an error, then 20 images and a timeout, and 7
  // lines of the log. Without this, 10 empty records would be the same, too.
  CHECK(std::count(first.begin(), first.end(), '\n') == 12 + 21 + 7);
  for (int run = 2; run <= 10; ++run) {
    CHECK(record_of({4, std::chrono::milliseconds(0)}) == first);
  }
  // How fast the application is, and how many buffers it has, change nothing.
  CHECK(record_of({1, std::chrono::milliseconds(0)}) == first);
  CHECK(record_of({4, std::chrono::milliseconds(20)}) == first);
}

}  // namespace

int main() {
  Producer::instance().load_settings = quiet_settings;
  test_before_init();
  test_last_error();
  test_a_mistake_in_the_settings();
  test_the_library_closes_the_video();
  test_second_open_is_refused();
  test_wrong_handles();
  test_lists_and_names();
  test_ports();
  test_life_of_a_buffer();
  test_images_arrive();
  test_size_of_images();
  test_closing_the_stream_ends_the_acquisition();
  test_one_image_is_dropped();
  test_failures_and_their_log();
  test_the_log_goes_on_after_the_library_closes();
  test_an_incomplete_image();
  test_an_image_without_a_buffer_has_no_failure();
  test_a_thousand_images();
  test_each_start_begins_with_the_first_image();
  test_realtime_follows_the_clock();
  test_realtime_loses_images_without_a_buffer();
  test_realtime_makes_no_more_images_than_wanted();
  test_images_that_wait_for_the_application();
  test_realtime_waits();
  test_close_one_by_one();
  test_missing_functions();
  test_small_buffer_is_refused();
  test_waiting_ends();
  test_waiting_ends_when_the_event_is_replaced();
  test_a_stall_begins_with_the_wait();
  test_a_stall_as_long_as_the_wait_is_no_timeout();
  test_wait_goes_on_after_a_stall();
  test_realtime_goes_on_after_a_stall();
  test_the_acquisition_ends_in_a_stall(Pace::kWait);
  test_the_acquisition_ends_in_a_stall(Pace::kRealtime);
  test_a_disconnect_and_opening_again();
  test_a_disconnect_comes_at_each_start();
  test_realtime_delivers_the_images_before_a_disconnect();
  test_a_disconnect_ends_a_wait();
  test_a_video_that_becomes_shorter(Pace::kWait);
  test_a_video_that_becomes_shorter(Pace::kRealtime);
  test_ten_runs_are_the_same();
}
