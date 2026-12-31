#include "gentl/producer.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>

#include "camera/video.h"
#include "gentl/call.h"

namespace fault_lab {
namespace {

constexpr std::array<Module, 5> kModules = {
    Module::kSystem, Module::kInterface, Module::kDevice, Module::kRemoteDevice,
    Module::kStream};

[[noreturn]] void invalid_handle() {
  throw Failure(GenTL::GC_ERR_INVALID_HANDLE, "the handle is not open");
}

}  // namespace

void discard(std::deque<Buffer*>& queue) {
  for (Buffer* const buffer : queue) {
    buffer->queued = false;
  }
  queue.clear();
}

std::uint64_t steady_ns() {
  const auto now = std::chrono::steady_clock::now().time_since_epoch();
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
}

Producer& Producer::instance() {
  static Producer producer;
  return producer;
}

void* Producer::handle(Module module) {
  static std::array<char, kModules.size()> tags{};
  return &tags.at(static_cast<std::size_t>(module));
}

void* Producer::event_handle() {
  static char tag = 0;
  return &tag;
}

bool Producer::is_open(Module module) const {
  switch (module) {
    case Module::kSystem:
      return system_open;
    case Module::kInterface:
      return interface_open;
    case Module::kDevice:
    case Module::kRemoteDevice:
      return device_open;
    case Module::kStream:
      return stream.open;
  }
  return false;
}

void Producer::require_open(void* handle, Module module) const {
  if (handle != Producer::handle(module) || !is_open(module)) {
    invalid_handle();
  }
}

void Producer::require_event(void* handle) const {
  if (handle != event_handle() || !stream.event_registered) {
    invalid_handle();
  }
}

Buffer& Producer::buffer(void* handle) {
  const auto found = stream.buffers.find(handle);
  if (found == stream.buffers.end()) {
    invalid_handle();
  }
  return *found->second;
}

Module Producer::module(void* handle) const {
  const auto* const found = std::find_if(
      kModules.data(), kModules.data() + kModules.size(), [&](Module module) {
        return handle == Producer::handle(module) && is_open(module);
      });
  if (found == kModules.data() + kModules.size()) {
    invalid_handle();
  }
  return *found;
}

void Producer::close_system() {
  close_interface();
  system_open = false;
  interface_announced = false;
}

void Producer::close_interface() {
  close_device();
  interface_open = false;
  device_announced = false;
}

void Producer::close_device() {
  close_stream();
  camera.reset();
  disconnected = false;
  device_open = false;
}

void Producer::close_stream() {
  unregister_event();
  stream = Stream{};
  if (camera != nullptr) {
    camera->set_streaming(false);
  }
}

void Producer::unregister_event() {
  stream.event_registered = false;
  ++unregistrations;
  stream.kills = 0;
  discard(stream.output);
  changed.notify_all();
}

bool Producer::camera_answers() const {
  return !disconnected || !stream.output.empty();
}

bool Producer::acquiring() const {
  return stream.running && camera != nullptr && camera->acquiring() &&
         !disconnected;
}

bool Producer::wants_images() const {
  return acquiring() && stream.images_left > 0;
}

void Producer::restart() {
  if (acquiring()) {
    ++starts;
  }
  stream.start_ns = clock();
  stream.last_number = 0;
  stream.delivered = 0;
  stream.underruns = 0;
  stream.stalled_image = 0;
  stream.stalled_ns = 0;
  stream.stall_end_ns = 0;
}

bool Producer::is_due(std::uint64_t number) const {
  return clock() - stream.start_ns >=
         camera->time_of(number) + stream.stalled_ns;
}

const Fault* Producer::next_fault() const {
  return find_fault(settings.faults, starts, stream.last_number + 1);
}

bool Producer::next_is(FaultKind kind) const {
  const Fault* const fault = next_fault();
  return fault != nullptr && fault->kind == kind;
}

bool Producer::stalls_next() const {
  return next_is(FaultKind::kStall) &&
         stream.stalled_image != stream.last_number + 1;
}

// It takes no buffer, so only its number shows that it was there.
void Producer::drop_image() {
  log.add(log_line(*next_fault(), starts));
  ++stream.last_number;
}

// The image comes later, with the same number.
void Producer::begin_stall() {
  const Fault& fault = *next_fault();
  const std::uint64_t length_ns = fault.stall_ms * 1'000'000;
  log.add(log_line(fault, starts));
  stream.stalled_image = fault.image;
  stream.stalled_ns += length_ns;
  stream.stall_end_ns = clock() + length_ns;
}

void Producer::disconnect() {
  log.add(log_line(*next_fault(), starts));
  disconnected = true;
}

void Producer::catch_up() {
  if (settings.pace != Pace::kRealtime) {
    return;
  }
  while (wants_images() && is_due(stream.last_number + 1)) {
    if (next_is(FaultKind::kDrop)) {
      drop_image();
    } else if (next_is(FaultKind::kDisconnect)) {
      disconnect();
    } else if (stalls_next()) {
      begin_stall();
    } else if (stream.queue.empty()) {
      ++stream.last_number;
      ++stream.underruns;
    } else {
      make_image();
    }
  }
}

std::optional<std::chrono::nanoseconds> Producer::until_next_image() const {
  if (!wants_images()) {
    return std::nullopt;
  }
  const std::uint64_t now = clock();
  if (settings.pace == Pace::kWait) {
    if (stream.queue.empty()) {
      return std::nullopt;
    }
    const std::uint64_t end = stream.stall_end_ns;
    return std::chrono::nanoseconds(end > now ? end - now : 0);
  }
  const std::uint64_t due = stream.start_ns + stream.stalled_ns +
                            camera->time_of(stream.last_number + 1);
  return std::chrono::nanoseconds(due > now ? due - now : 0);
}

std::size_t Producer::images_ready() {
  if (settings.pace != Pace::kWait || !wants_images()) {
    return stream.output.size();
  }
  while (next_is(FaultKind::kDrop)) {
    drop_image();
  }
  if (next_is(FaultKind::kDisconnect)) {
    disconnect();
  } else if (stalls_next()) {
    begin_stall();
  }
  return stream.output.size() + images_without_waiting();
}

// With Pace::kWait: the images that the application gets by only asking.
std::size_t Producer::images_without_waiting() const {
  if (clock() < stream.stall_end_ns) {
    return 0;
  }
  const auto most = static_cast<std::size_t>(
      std::min<std::uint64_t>(stream.queue.size(), stream.images_left));
  std::size_t images = 0;
  for (std::uint64_t number = stream.last_number + 1; images < most; ++number) {
    const Fault* const fault = find_fault(settings.faults, starts, number);
    if (fault == nullptr || fault->kind == FaultKind::kIncomplete ||
        number == stream.stalled_image) {
      ++images;
    } else if (fault->kind != FaultKind::kDrop) {
      break;  // a stall that has not begun yet, or a disconnect
    }
  }
  return images;
}

// Another image instead would make the result of a test wrong without a sign,
// so the camera is gone, as after a disconnect. The log has only the failures
// from the settings, so the reason is not there.
void Producer::lose_video(const VideoError& error) {
  std::cerr << kSystemId << ": video \""
            << settings.camera.video->file().u8string()
            << "\": " << error.what() << '\n';
  disconnected = true;
}

void Producer::make_image() {
  const Fault* const fault = next_fault();
  Buffer& next = *stream.queue.front();
  try {
    camera->render(stream.last_number + 1, next.base);
  } catch (const VideoError& error) {
    lose_video(error);
    return;
  }
  stream.queue.pop_front();
  ++stream.last_number;
  next.filled = true;
  next.width = camera->width();
  next.height = camera->height();
  next.image_bytes = camera->payload_size();
  next.filled_bytes = next.image_bytes;
  if (fault != nullptr && fault->kind == FaultKind::kIncomplete) {
    next.filled_bytes = filled_bytes(fault->filled, next.image_bytes);
    std::fill(next.base + next.filled_bytes, next.base + next.image_bytes,
              std::uint8_t{0});
    log.add(log_line(*fault, starts));
  }
  next.frame_id = stream.last_number;
  // The time when the image was due, and not when this function ran: a camera
  // does not get slower because the computer does.
  next.timestamp_ns = camera->time_of(stream.last_number) + stream.stalled_ns;
  stream.output.push_back(&next);
  ++stream.events_fired;
  if (stream.images_left != GENTL_INFINITE) {
    --stream.images_left;
  }
}

Buffer& Producer::deliver() {
  if (stream.output.empty()) {
    make_image();
    require_answer(*this);
  }
  Buffer& oldest = *stream.output.front();
  stream.output.pop_front();
  oldest.queued = false;
  ++stream.delivered;
  return oldest;
}

}  // namespace fault_lab
