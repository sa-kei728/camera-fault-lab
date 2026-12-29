// Tests the functions of GenTL directly, for what Harvester never does.
#include <GenTL.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "camera/registers.h"
#include "check.h"

using namespace GenTL;

namespace {

using fault_lab::Register;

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
  CHECK(ask(&type, &value, &size) == GC_ERR_SUCCESS);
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
    CHECK(open_device(&device) == GC_ERR_SUCCESS);
    CHECK(DevGetPort(device, &port) == GC_ERR_SUCCESS);
    const std::string stream_id = first_id([&](char* text, size_t* size) {
      return DevGetDataStreamID(device, 0, text, size);
    });
    CHECK(DevOpenDataStream(device, stream_id.c_str(), &stream) ==
          GC_ERR_SUCCESS);
    CHECK(GCRegisterEvent(stream, EVENT_NEW_BUFFER, &event) == GC_ERR_SUCCESS);
  }
  ~Session() { CHECK(GCCloseLib() == GC_ERR_SUCCESS); }
  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;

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

  GC_ERROR start_camera() const {
    return write(Register::kAcquisitionStart, 1);
  }

  GC_ERROR wait(std::uint64_t timeout_ms) const {
    EVENT_NEW_BUFFER_DATA data = {};
    std::size_t size = sizeof data;
    return EventGetData(event, &data, &size, timeout_ms);
  }
};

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

}  // namespace

int main() {
  test_before_init();
  test_last_error();
  test_second_open_is_refused();
  test_wrong_handles();
  test_lists_and_names();
  test_ports();
  test_life_of_a_buffer();
  test_images_arrive();
  test_size_of_images();
  test_closing_the_stream_ends_the_acquisition();
  test_one_image_is_dropped();
  test_close_one_by_one();
  test_missing_functions();
  test_small_buffer_is_refused();
  test_waiting_ends();
}
