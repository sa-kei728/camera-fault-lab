// The state behind the handles: one interface with one device with one stream.
#pragma once

#include <GenTL.h>

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

#include "camera/camera.h"

namespace fault_lab {

constexpr const char* kSystemId = "camera-fault-lab";
constexpr const char* kSystemName = "camera-fault-lab virtual camera";
constexpr const char* kInterfaceId = "camera-fault-lab-interface-0";
constexpr const char* kDeviceId = "camera-fault-lab-device-0";
constexpr const char* kStreamId = "camera-fault-lab-stream-0";
constexpr const char* kProducerFileName = "camera_fault_lab.cti";

struct Buffer {
  std::uint8_t* base = nullptr;
  std::size_t size = 0;
  void* user_pointer = nullptr;
  std::vector<std::uint8_t> own_memory;  // empty when the application has it
  bool queued = false;
  bool filled = false;
  // About the image in it. The camera may have changed its size since then.
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::size_t image_bytes = 0;
  std::uint64_t frame_id = 0;
  std::uint64_t timestamp_ns = 0;
};

// A handle is the address of one of these, or of a Buffer. An application may
// pass anything, so a handle is only compared, and never followed.
enum class Module : std::uint8_t {
  kSystem,
  kInterface,
  kDevice,
  kRemoteDevice,
  kStream,
};

struct Stream {
  bool open = false;
  bool running = false;
  std::map<void*, std::unique_ptr<Buffer>> buffers;
  std::deque<Buffer*> queue;
  std::uint64_t images_left = 0;
  // Both count from the start of the acquisition.
  std::uint64_t last_number = 0;  // of the images that the camera made
  std::uint64_t delivered = 0;

  bool event_registered = false;
  std::uint64_t events_fired = 0;
  std::uint64_t kills = 0;  // calls of EventGetData that have to end
};

class Producer {
 public:
  static Producer& instance();

  std::mutex mutex;
  std::condition_variable changed;

  bool initialized = false;
  bool system_open = false;
  bool interface_open = false;
  bool device_open = false;
  bool interface_announced = false;
  bool device_announced = false;
  Stream stream;
  std::unique_ptr<Camera> camera;  // from opening the device to closing it

  static void* handle(Module module);
  static void* event_handle();

  // These throw GC_ERR_INVALID_HANDLE when the handle is not an open one.
  void require_open(void* handle, Module module) const;
  void require_event(void* handle) const;
  Buffer& buffer(void* handle);
  Module module(void* handle) const;

  // Each also closes what was opened from it.
  void close_system();
  void close_interface();
  void close_device();
  void close_stream();
  void unregister_event();

  // The number of images that EventGetData could return without waiting.
  std::size_t images_ready() const;

  // Fills the buffer that waits longest. Only when images_ready() is not 0.
  Buffer& deliver();

 private:
  bool is_open(Module module) const;
};

}  // namespace fault_lab
