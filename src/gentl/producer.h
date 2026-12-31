// The state behind the handles: one interface with one device with one stream.
#pragma once

#include <GenTL.h>

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

#include "camera/camera.h"
#include "camera/fault_log.h"
#include "camera/faults.h"
#include "camera/settings.h"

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
  std::size_t filled_bytes = 0;  // less than image_bytes when incomplete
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
  // A buffer waits in the first queue for an image, and in the second one,
  // with the image, for the application. With Pace::kWait the second one stays
  // empty.
  std::deque<Buffer*> queue;
  std::deque<Buffer*> output;
  std::uint64_t images_left = 0;
  // These start again with each acquisition.
  std::uint64_t start_ns = 0;     // on the clock of the producer
  std::uint64_t last_number = 0;  // of the images that the camera made
  std::uint64_t delivered = 0;
  std::uint64_t underruns = 0;      // images that found no buffer
  std::uint64_t stalled_image = 0;  // the last one that a stall held back
  std::uint64_t stalled_ns = 0;     // all stalls together
  std::uint64_t stall_end_ns = 0;   // on the clock; only for Pace::kWait

  bool event_registered = false;
  std::uint64_t events_fired = 0;
  std::uint64_t kills = 0;  // calls of EventGetData that have to end
};

// Takes all buffers out of one of the queues.
void discard(std::deque<Buffer*>& queue);

std::uint64_t steady_ns();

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
  bool disconnected = false;       // only opening the device again helps
  Settings settings;               // from GCInitLib to GCCloseLib
  FaultLog log;
  // The acquisitions since the library was loaded. Closing it keeps the count.
  std::uint64_t starts = 0;
  // The registrations of the event that ended since then. A call that waits
  // sees by it that its own one ended, also when there is a new one already.
  std::uint64_t unregistrations = 0;
  // Tests put another clock here, so that they do not depend on the speed of
  // the computer.
  std::uint64_t (*clock)() = steady_ns;
  // And other settings here, for GCInitLib.
  std::function<Settings()> load_settings = settings_from_environment;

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

  // False after a disconnect, as soon as the application has all the images
  // from before it.
  bool camera_answers() const;

  // True while both the stream and the camera are started.
  bool acquiring() const;

  // Starts to count the images and their times from the beginning. An
  // acquisition is under way only when both the stream and the camera started.
  void restart();

  // Makes the images whose time has come. No thread does that by itself, so
  // each function of GenTL calls this before anything else. That gives the
  // same result, because an application sees images only through a function.
  void catch_up();

  // The time until the camera makes an image or a stall begins, or nothing when
  // only a call of a function can lead to one.
  std::optional<std::chrono::nanoseconds> until_next_image() const;

  // The number of images that EventGetData could return without waiting. Who
  // asks for it waits for an image, so with Pace::kWait a stall or a disconnect
  // begins here.
  std::size_t images_ready();

  // Hands over the oldest image. Only when images_ready() is not 0. Throws
  // GC_ERR_IO when the camera cannot read its video any more.
  Buffer& deliver();

 private:
  bool is_open(Module module) const;
  bool wants_images() const;
  bool is_due(std::uint64_t number) const;
  const Fault* next_fault() const;
  bool next_is(FaultKind kind) const;
  bool stalls_next() const;
  void drop_image();
  void begin_stall();
  void disconnect();
  std::size_t images_without_waiting() const;
  void lose_video(const VideoError& error);
  // Makes none, and disconnects, when the video cannot be read any more.
  void make_image();
};

}  // namespace fault_lab
