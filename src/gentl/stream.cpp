// The functions for the stream and its buffers, through which images arrive.
#include <GenTL.h>

#include <algorithm>
#include <iterator>
#include <utility>

#include "gentl/call.h"
#include "gentl/producer.h"

using namespace fault_lab;
using namespace GenTL;

namespace {

constexpr std::size_t kMinimumBuffers = 1;
constexpr std::size_t kBufferAlignment = 1;

Info stream_info(const Producer& producer, STREAM_INFO_CMD command) {
  const Stream& stream = producer.stream;
  switch (command) {
    case STREAM_INFO_ID:
      return kStreamId;
    case STREAM_INFO_NUM_DELIVERED:
      return stream.delivered;
    case STREAM_INFO_NUM_STARTED:
      return stream.last_number;
    case STREAM_INFO_NUM_UNDERRUN:
      return stream.underruns;
    case STREAM_INFO_NUM_ANNOUNCED:
      return Size{stream.buffers.size()};
    case STREAM_INFO_NUM_QUEUED:
      return Size{stream.queue.size()};
    case STREAM_INFO_NUM_AWAIT_DELIVERY:
      return Size{producer.images_ready()};
    case STREAM_INFO_PAYLOAD_SIZE:
      return Size{producer.camera->payload_size()};
    case STREAM_INFO_IS_GRABBING:
      return bool8_t{stream.running};
    case STREAM_INFO_DEFINES_PAYLOADSIZE:
      return bool8_t{true};
    case STREAM_INFO_TLTYPE:
      return TLTypeCustomName;
    case STREAM_INFO_NUM_CHUNKS_MAX:
      return Size{0};
    case STREAM_INFO_BUF_ANNOUNCE_MIN:
      return Size{kMinimumBuffers};
    case STREAM_INFO_BUF_ALIGNMENT:
      return Size{kBufferAlignment};
    default:
      unknown_command(command);
  }
}

// What describes the image, and not the buffer that it is in.
Info image_info(const Buffer& buffer, BUFFER_INFO_CMD command) {
  if (!buffer.filled) {
    throw Failure(GC_ERR_NO_DATA, "there is no image in the buffer yet");
  }
  switch (command) {
    case BUFFER_INFO_TIMESTAMP:
    case BUFFER_INFO_TIMESTAMP_NS:
      return buffer.timestamp_ns;
    case BUFFER_INFO_FRAMEID:
      return buffer.frame_id;
    case BUFFER_INFO_SIZE_FILLED:
      return Size{buffer.filled_bytes};
    case BUFFER_INFO_DATA_SIZE:  // what should have arrived
      return Size{buffer.image_bytes};
    case BUFFER_INFO_WIDTH:
      return Size{buffer.width};
    case BUFFER_INFO_HEIGHT:
    case BUFFER_INFO_DELIVERED_IMAGEHEIGHT:
      return Size{buffer.height};
    case BUFFER_INFO_XOFFSET:
    case BUFFER_INFO_YOFFSET:
    case BUFFER_INFO_XPADDING:
    case BUFFER_INFO_YPADDING:
    case BUFFER_INFO_IMAGEOFFSET:
    case BUFFER_INFO_DELIVERED_CHUNKPAYLOADSIZE:
      return Size{0};
    case BUFFER_INFO_PAYLOADTYPE:
      return Size{PAYLOAD_TYPE_IMAGE};
    case BUFFER_INFO_PIXELFORMAT:
      return std::uint64_t{kPixelFormatMono8};
    case BUFFER_INFO_PIXELFORMAT_NAMESPACE:
      return std::uint64_t{PIXELFORMAT_NAMESPACE_PFNC_32BIT};
    case BUFFER_INFO_PIXEL_ENDIANNESS:
      return std::int32_t{PIXELENDIANNESS_LITTLE};
    default:
      unknown_command(command);
  }
}

Info buffer_info(const Buffer& buffer, BUFFER_INFO_CMD command) {
  switch (command) {
    case BUFFER_INFO_BASE:
      return static_cast<void*>(buffer.base);
    case BUFFER_INFO_SIZE:
      return Size{buffer.size};
    case BUFFER_INFO_USER_PTR:
      return buffer.user_pointer;
    case BUFFER_INFO_TLTYPE:
      return TLTypeCustomName;
    case BUFFER_INFO_NEW_DATA:
    case BUFFER_INFO_IMAGEPRESENT:
      return bool8_t{buffer.filled};
    case BUFFER_INFO_IS_QUEUED:
      return bool8_t{buffer.queued};
    case BUFFER_INFO_IS_INCOMPLETE:
      return bool8_t{buffer.filled_bytes < buffer.image_bytes};
    case BUFFER_INFO_IS_ACQUIRING:
    case BUFFER_INFO_DATA_LARGER_THAN_BUFFER:
    case BUFFER_INFO_CONTAINS_CHUNKDATA:
    case BUFFER_INFO_IS_COMPOSITE:
      return bool8_t{false};
    default:
      return image_info(buffer, command);
  }
}

void require_room(const Producer& producer, const Buffer& buffer) {
  if (buffer.size < producer.camera->payload_size()) {
    throw Failure(GC_ERR_BUFFER_TOO_SMALL, "an image does not fit in a buffer");
  }
}

BUFFER_HANDLE announce(Producer& producer, std::unique_ptr<Buffer> buffer) {
  // While images arrive, nothing else looks at the size any more.
  if (producer.stream.running) {
    require_room(producer, *buffer);
  }
  void* const handle = buffer.get();
  producer.stream.buffers.emplace(handle, std::move(buffer));
  return handle;
}

void enqueue(Stream& stream, Buffer& buffer) {
  if (buffer.queued) {
    return;
  }
  stream.queue.push_back(&buffer);
  buffer.queued = true;
  buffer.filled = false;
}

void enqueue_all(Stream& stream) {
  for (const auto& entry : stream.buffers) {
    enqueue(stream, *entry.second);
  }
}

}  // namespace

GC_ERROR GC_CALLTYPE GenTL::DSClose(DS_HANDLE stream) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(stream, Module::kStream);
    producer.close_stream();
  });
}

GC_ERROR GC_CALLTYPE GenTL::DSGetInfo(DS_HANDLE stream, STREAM_INFO_CMD command,
                                      INFO_DATATYPE* type, void* buffer,
                                      size_t* size) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(stream, Module::kStream);
    write_info(stream_info(producer, command), type, buffer, size);
  });
}

GC_ERROR GC_CALLTYPE GenTL::DSAnnounceBuffer(DS_HANDLE stream, void* memory,
                                             size_t size, void* user_pointer,
                                             BUFFER_HANDLE* handle) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(stream, Module::kStream);
    require(memory, "pBuffer");
    require(handle, "phBuffer");
    auto buffer = std::make_unique<Buffer>();
    buffer->base = static_cast<std::uint8_t*>(memory);
    buffer->size = size;
    buffer->user_pointer = user_pointer;
    *handle = announce(producer, std::move(buffer));
  });
}

GC_ERROR GC_CALLTYPE GenTL::DSAllocAndAnnounceBuffer(DS_HANDLE stream,
                                                     size_t size,
                                                     void* user_pointer,
                                                     BUFFER_HANDLE* handle) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(stream, Module::kStream);
    require(handle, "phBuffer");
    auto buffer = std::make_unique<Buffer>();
    buffer->own_memory.resize(size);
    buffer->base = buffer->own_memory.data();
    buffer->size = size;
    buffer->user_pointer = user_pointer;
    *handle = announce(producer, std::move(buffer));
  });
}

GC_ERROR GC_CALLTYPE GenTL::DSRevokeBuffer(DS_HANDLE stream,
                                           BUFFER_HANDLE handle, void** memory,
                                           void** user_pointer) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(stream, Module::kStream);
    const Buffer& buffer = producer.buffer(handle);
    if (buffer.queued) {
      throw Failure(GC_ERR_BUSY, "the buffer is in the queue");
    }
    if (memory != nullptr) {
      // Memory of this library is gone after this call.
      *memory = buffer.own_memory.empty() ? buffer.base : nullptr;
    }
    if (user_pointer != nullptr) {
      *user_pointer = buffer.user_pointer;
    }
    producer.stream.buffers.erase(handle);
  });
}

GC_ERROR GC_CALLTYPE GenTL::DSQueueBuffer(DS_HANDLE stream,
                                          BUFFER_HANDLE handle) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(stream, Module::kStream);
    enqueue(producer.stream, producer.buffer(handle));
    producer.changed.notify_all();
  });
}

GC_ERROR GC_CALLTYPE GenTL::DSFlushQueue(DS_HANDLE stream,
                                         ACQ_QUEUE_TYPE operation) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(stream, Module::kStream);
    switch (operation) {
      case ACQ_QUEUE_INPUT_TO_OUTPUT:
        throw Failure(GC_ERR_NOT_IMPLEMENTED, "no delivery without an image");
      case ACQ_QUEUE_OUTPUT_DISCARD:
        discard(producer.stream.output);
        break;
      case ACQ_QUEUE_ALL_TO_INPUT:
        discard(producer.stream.output);
        enqueue_all(producer.stream);
        break;
      case ACQ_QUEUE_UNQUEUED_TO_INPUT:
        enqueue_all(producer.stream);
        break;
      case ACQ_QUEUE_ALL_DISCARD:
        discard(producer.stream.queue);
        discard(producer.stream.output);
        break;
      default:
        throw Failure(GC_ERR_INVALID_PARAMETER, "unknown operation");
    }
    producer.changed.notify_all();
  });
}

GC_ERROR GC_CALLTYPE GenTL::DSStartAcquisition(DS_HANDLE stream,
                                               ACQ_START_FLAGS /*flags*/,
                                               uint64_t image_count) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(stream, Module::kStream);
    Stream& state = producer.stream;
    if (state.running) {
      throw Failure(GC_ERR_RESOURCE_IN_USE, "the acquisition is running");
    }
    for (const auto& entry : state.buffers) {
      require_room(producer, *entry.second);
    }
    state.running = true;
    producer.camera->set_streaming(true);
    state.images_left = image_count;
    producer.restart();
    producer.changed.notify_all();
  });
}

GC_ERROR GC_CALLTYPE GenTL::DSStopAcquisition(DS_HANDLE stream,
                                              ACQ_STOP_FLAGS /*flags*/) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(stream, Module::kStream);
    if (!producer.stream.running) {
      throw Failure(GC_ERR_RESOURCE_IN_USE, "the acquisition is not running");
    }
    producer.stream.running = false;
    producer.camera->set_streaming(false);
  });
}

GC_ERROR GC_CALLTYPE GenTL::DSGetBufferID(DS_HANDLE stream, uint32_t index,
                                          BUFFER_HANDLE* handle) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(stream, Module::kStream);
    require(handle, "phBuffer");
    const auto& buffers = producer.stream.buffers;
    if (index >= buffers.size()) {
      throw Failure(GC_ERR_INVALID_INDEX, "there are fewer buffers");
    }
    *handle = std::next(buffers.begin(), index)->first;
  });
}

GC_ERROR GC_CALLTYPE GenTL::DSGetBufferInfo(DS_HANDLE stream,
                                            BUFFER_HANDLE handle,
                                            BUFFER_INFO_CMD command,
                                            INFO_DATATYPE* type, void* buffer,
                                            size_t* size) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(stream, Module::kStream);
    write_info(buffer_info(producer.buffer(handle), command), type, buffer,
               size);
  });
}
