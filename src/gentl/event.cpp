// The functions for events. The only one is that a new image is in a buffer.
#include <GenTL.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstring>

#include "gentl/call.h"
#include "gentl/producer.h"

using namespace fault_lab;
using namespace GenTL;

namespace {

// Longer waits count as endless, because adding them to the clock overflows.
constexpr std::chrono::milliseconds kLongestWait = std::chrono::hours(24) * 365;

void require_new_buffer(const Producer& producer, EVENTSRC_HANDLE source,
                        EVENT_TYPE event) {
  if (producer.module(source) != Module::kStream || event != EVENT_NEW_BUFFER) {
    throw Failure(GC_ERR_NOT_IMPLEMENTED, "there is only EVENT_NEW_BUFFER");
  }
}

// The number is that of Producer::unregistrations when the wait began.
void throw_if_cancelled(Producer& producer, std::uint64_t unregistrations) {
  if (producer.unregistrations != unregistrations) {
    throw Failure(GC_ERR_ABORT, "the event was unregistered");
  }
  if (producer.stream.kills > 0) {
    --producer.stream.kills;
    throw Failure(GC_ERR_ABORT, "EventKill ended the wait");
  }
}

[[noreturn]] void throw_timeout(Producer& producer,
                                std::uint64_t unregistrations) {
  throw_if_cancelled(producer, unregistrations);
  throw Failure(GC_ERR_TIMEOUT, "no image arrived in time");
}

// Returns when an image is ready, and throws when the wait ends without one.
void wait_for_image(Producer& producer, std::unique_lock<std::mutex>& lock,
                    std::uint64_t timeout_ms) {
  const std::uint64_t unregistrations = producer.unregistrations;
  const auto has_ended = [&] {
    return producer.unregistrations != unregistrations ||
           producer.stream.kills > 0 || producer.images_ready() > 0 ||
           !producer.camera_answers();
  };
  // A stall can begin here. It has to begin before the time of this wait does:
  // then a stall that is as long as the wait always ends in time.
  bool ended = has_ended();
  using Clock = std::chrono::steady_clock;
  const Clock::time_point start = Clock::now();
  const bool is_endless =
      timeout_ms > static_cast<std::uint64_t>(kLongestWait.count());
  const std::chrono::milliseconds timeout =
      is_endless ? kLongestWait : std::chrono::milliseconds(timeout_ms);
  while (!ended) {
    std::chrono::nanoseconds left = kLongestWait;
    if (!is_endless) {
      left = start + timeout - Clock::now();
    }
    if (left <= std::chrono::nanoseconds::zero()) {
      throw_timeout(producer, unregistrations);
    }
    const std::chrono::nanoseconds next =
        producer.until_next_image().value_or(kLongestWait);
    const std::cv_status status =
        producer.changed.wait_for(lock, std::min(left, next));
    // Not even when the computer woke up so late that the image is there now.
    if (next > left && status == std::cv_status::timeout) {
      throw_timeout(producer, unregistrations);
    }
    producer.catch_up();
    ended = has_ended();
  }
  throw_if_cancelled(producer, unregistrations);
  require_answer(producer);
}

Info event_info(Producer& producer, EVENT_INFO_CMD command) {
  switch (command) {
    case EVENT_EVENT_TYPE:
      return std::int32_t{EVENT_NEW_BUFFER};
    case EVENT_NUM_IN_QUEUE:
      return Size{producer.images_ready()};
    case EVENT_NUM_FIRED:
      return producer.stream.events_fired;
    case EVENT_SIZE_MAX:
    case EVENT_INFO_DATA_SIZE_MAX:
      return Size{sizeof(EVENT_NEW_BUFFER_DATA)};
    default:
      unknown_command(command);
  }
}

}  // namespace

GC_ERROR GC_CALLTYPE GenTL::GCRegisterEvent(EVENTSRC_HANDLE source,
                                            EVENT_TYPE event,
                                            EVENT_HANDLE* handle) {
  return locked([&](Producer& producer, auto&) {
    require_new_buffer(producer, source, event);
    require(handle, "phEvent");
    if (producer.stream.event_registered) {
      throw Failure(GC_ERR_RESOURCE_IN_USE, "the event is registered");
    }
    producer.stream.event_registered = true;
    *handle = Producer::event_handle();
  });
}

GC_ERROR GC_CALLTYPE GenTL::GCUnregisterEvent(EVENTSRC_HANDLE source,
                                              EVENT_TYPE event) {
  return locked([&](Producer& producer, auto&) {
    require_new_buffer(producer, source, event);
    producer.require_event(Producer::event_handle());
    producer.unregister_event();
  });
}

GC_ERROR GC_CALLTYPE GenTL::EventGetData(EVENT_HANDLE event, void* buffer,
                                         size_t* size, uint64_t timeout_ms) {
  return locked([&](Producer& producer, std::unique_lock<std::mutex>& lock) {
    producer.require_event(event);
    require(buffer, "pBuffer");
    require(size, "piSize");
    // Before the wait, so that no image gets lost in an error.
    if (*size < sizeof(EVENT_NEW_BUFFER_DATA)) {
      throw Failure(GC_ERR_BUFFER_TOO_SMALL, "the buffer is too small");
    }
    wait_for_image(producer, lock, timeout_ms);
    Buffer& image = producer.deliver();
    const EVENT_NEW_BUFFER_DATA data = {&image, image.user_pointer};
    std::memcpy(buffer, &data, sizeof data);
    *size = sizeof data;
  });
}

GC_ERROR GC_CALLTYPE GenTL::EventGetInfo(EVENT_HANDLE event,
                                         EVENT_INFO_CMD command,
                                         INFO_DATATYPE* type, void* buffer,
                                         size_t* size) {
  return locked([&](Producer& producer, auto&) {
    producer.require_event(event);
    write_info(event_info(producer, command), type, buffer, size);
  });
}

// Each event belongs to a buffer that waits with its image.
GC_ERROR GC_CALLTYPE GenTL::EventFlush(EVENT_HANDLE event) {
  return locked([&](Producer& producer, auto&) {
    producer.require_event(event);
    discard(producer.stream.output);
  });
}

GC_ERROR GC_CALLTYPE GenTL::EventKill(EVENT_HANDLE event) {
  return locked([&](Producer& producer, auto&) {
    producer.require_event(event);
    ++producer.stream.kills;
    producer.changed.notify_all();
  });
}
