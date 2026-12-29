#include "gentl/producer.h"

#include <algorithm>
#include <array>
#include <chrono>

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
  stream.kills = 0;
  discard(stream.output);
  changed.notify_all();
}

bool Producer::acquiring() const {
  return stream.running && camera != nullptr && camera->acquiring();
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
}

bool Producer::is_due(std::uint64_t number) const {
  return clock() - stream.start_ns >= camera->time_of(number);
}

const Fault* Producer::next_fault() const {
  return find_fault(settings.faults, starts, stream.last_number + 1);
}

bool Producer::drops_next() const {
  const Fault* const fault = next_fault();
  return fault != nullptr && fault->kind == FaultKind::kDrop;
}

// It takes no buffer, so only its number shows that it was there.
void Producer::drop_image() {
  log.add(log_line(*next_fault(), starts));
  ++stream.last_number;
}

void Producer::catch_up() {
  if (settings.pace != Pace::kRealtime) {
    return;
  }
  while (wants_images() && is_due(stream.last_number + 1)) {
    if (drops_next()) {
      drop_image();
    } else if (stream.queue.empty()) {
      ++stream.last_number;
      ++stream.underruns;
    } else {
      make_image();
    }
  }
}

std::chrono::nanoseconds Producer::until_next_image(
    std::chrono::nanoseconds longest) const {
  if (settings.pace != Pace::kRealtime || !wants_images()) {
    return longest;
  }
  const std::uint64_t due =
      stream.start_ns + camera->time_of(stream.last_number + 1);
  const std::uint64_t now = clock();
  return std::min(longest, std::chrono::nanoseconds(due > now ? due - now : 0));
}

std::size_t Producer::images_ready() const {
  std::size_t ready = stream.output.size();
  if (settings.pace == Pace::kWait && wants_images()) {
    ready += static_cast<std::size_t>(
        std::min<std::uint64_t>(stream.queue.size(), stream.images_left));
  }
  return ready;
}

void Producer::make_image() {
  const Fault* const fault = next_fault();
  Buffer& next = *stream.queue.front();
  stream.queue.pop_front();
  ++stream.last_number;
  camera->render(stream.last_number, next.base);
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
  next.timestamp_ns = camera->time_of(stream.last_number);
  stream.output.push_back(&next);
  ++stream.events_fired;
  if (stream.images_left != GENTL_INFINITE) {
    --stream.images_left;
  }
}

Buffer& Producer::deliver() {
  if (stream.output.empty()) {
    while (drops_next()) {
      drop_image();
    }
    make_image();
  }
  Buffer& oldest = *stream.output.front();
  stream.output.pop_front();
  oldest.queued = false;
  ++stream.delivered;
  return oldest;
}

}  // namespace fault_lab
