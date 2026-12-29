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

std::uint64_t now_ns() {
  const auto now = std::chrono::steady_clock::now().time_since_epoch();
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
}

}  // namespace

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
  changed.notify_all();
}

std::size_t Producer::images_ready() const {
  if (!stream.running || camera == nullptr || !camera->acquiring()) {
    return 0;
  }
  return static_cast<std::size_t>(
      std::min<std::uint64_t>(stream.queue.size(), stream.images_left));
}

Buffer& Producer::deliver() {
  Buffer& next = *stream.queue.front();
  stream.queue.pop_front();
  ++stream.last_number;
  if (stream.last_number == kDroppedImage) {
    // It takes no buffer, so only its number shows that it was there.
    ++stream.last_number;
  }
  camera->render(stream.last_number, next.base);
  next.queued = false;
  next.filled = true;
  next.width = camera->width();
  next.height = camera->height();
  next.image_bytes = camera->payload_size();
  next.frame_id = stream.last_number;
  next.timestamp_ns = now_ns();
  ++stream.delivered;
  ++stream.events_fired;
  if (stream.images_left != GENTL_INFINITE) {
    --stream.images_left;
  }
  return next;
}

}  // namespace fault_lab
