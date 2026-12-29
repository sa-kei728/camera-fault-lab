// The functions of the interface that lead to the camera, and of the device.
#include <GenTL.h>

#include "gentl/call.h"
#include "gentl/producer.h"

using namespace fault_lab;
using namespace GenTL;

namespace {

constexpr std::uint64_t kTicksPerSecond = 1'000'000'000;

Info device_info(const Producer& producer, DEVICE_INFO_CMD command) {
  switch (command) {
    case DEVICE_INFO_ID:
      return kDeviceId;
    case DEVICE_INFO_VENDOR:
      return kVendor;
    case DEVICE_INFO_MODEL:
    case DEVICE_INFO_DISPLAYNAME:
      return kModel;
    case DEVICE_INFO_TLTYPE:
      return TLTypeCustomName;
    case DEVICE_INFO_ACCESS_STATUS:
      return std::int32_t{producer.device_open
                              ? DEVICE_ACCESS_STATUS_OPEN_READWRITE
                              : DEVICE_ACCESS_STATUS_READWRITE};
    case DEVICE_INFO_USER_DEFINED_NAME:
      return "";
    case DEVICE_INFO_SERIAL_NUMBER:
      return kSerialNumber;
    case DEVICE_INFO_VERSION:
      return kCameraVersion;
    case DEVICE_INFO_TIMESTAMP_FREQUENCY:
      return kTicksPerSecond;
    default:
      unknown_command(command);
  }
}

void require_device_id(const char* id) {
  require(id, "sDeviceID");
  if (std::string(id) != kDeviceId) {
    throw Failure(GC_ERR_INVALID_ID, "there is no device with this ID");
  }
}

}  // namespace

GC_ERROR GC_CALLTYPE GenTL::IFClose(IF_HANDLE interface_handle) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(interface_handle, Module::kInterface);
    producer.close_interface();
  });
}

// The device is always there. It counts as a change only the first time.
GC_ERROR GC_CALLTYPE GenTL::IFUpdateDeviceList(IF_HANDLE interface_handle,
                                               bool8_t* changed,
                                               uint64_t /*timeout*/) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(interface_handle, Module::kInterface);
    if (changed != nullptr) {
      *changed = !producer.device_announced;
    }
    producer.device_announced = true;
  });
}

GC_ERROR GC_CALLTYPE GenTL::IFGetNumDevices(IF_HANDLE interface_handle,
                                            uint32_t* count) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(interface_handle, Module::kInterface);
    require(count, "piNumDevices");
    *count = 1;
  });
}

GC_ERROR GC_CALLTYPE GenTL::IFGetDeviceID(IF_HANDLE interface_handle,
                                          uint32_t index, char* id,
                                          size_t* size) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(interface_handle, Module::kInterface);
    require_only_index(index);
    write_text(kDeviceId, id, size);
  });
}

GC_ERROR GC_CALLTYPE GenTL::IFGetDeviceInfo(IF_HANDLE interface_handle,
                                            const char* id,
                                            DEVICE_INFO_CMD command,
                                            INFO_DATATYPE* type, void* buffer,
                                            size_t* size) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(interface_handle, Module::kInterface);
    require_device_id(id);
    write_info(device_info(producer, command), type, buffer, size);
  });
}

GC_ERROR GC_CALLTYPE GenTL::IFOpenDevice(IF_HANDLE interface_handle,
                                         const char* id,
                                         DEVICE_ACCESS_FLAGS /*access*/,
                                         DEV_HANDLE* device) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(interface_handle, Module::kInterface);
    require_device_id(id);
    require(device, "phDevice");
    if (producer.device_open) {
      throw Failure(GC_ERR_RESOURCE_IN_USE, "the device is open");
    }
    producer.camera = std::make_unique<Camera>(producer.settings.camera);
    producer.device_open = true;
    *device = Producer::handle(Module::kDevice);
  });
}

GC_ERROR GC_CALLTYPE GenTL::DevClose(DEV_HANDLE device) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(device, Module::kDevice);
    producer.close_device();
  });
}

GC_ERROR GC_CALLTYPE GenTL::DevGetInfo(DEV_HANDLE device,
                                       DEVICE_INFO_CMD command,
                                       INFO_DATATYPE* type, void* buffer,
                                       size_t* size) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(device, Module::kDevice);
    write_info(device_info(producer, command), type, buffer, size);
  });
}

GC_ERROR GC_CALLTYPE GenTL::DevGetPort(DEV_HANDLE device, PORT_HANDLE* port) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(device, Module::kDevice);
    require(port, "phRemoteDevice");
    *port = Producer::handle(Module::kRemoteDevice);
  });
}

GC_ERROR GC_CALLTYPE GenTL::DevGetNumDataStreams(DEV_HANDLE device,
                                                 uint32_t* count) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(device, Module::kDevice);
    require(count, "piNumDataStreams");
    *count = 1;
  });
}

GC_ERROR GC_CALLTYPE GenTL::DevGetDataStreamID(DEV_HANDLE device,
                                               uint32_t index, char* id,
                                               size_t* size) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(device, Module::kDevice);
    require_only_index(index);
    write_text(kStreamId, id, size);
  });
}

GC_ERROR GC_CALLTYPE GenTL::DevOpenDataStream(DEV_HANDLE device, const char* id,
                                              DS_HANDLE* stream) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(device, Module::kDevice);
    require(id, "sDataStreamID");
    require(stream, "phDataStream");
    if (std::string(id) != kStreamId) {
      throw Failure(GC_ERR_INVALID_ID, "there is no stream with this ID");
    }
    if (producer.stream.open) {
      throw Failure(GC_ERR_RESOURCE_IN_USE, "the stream is open");
    }
    producer.stream.open = true;
    *stream = Producer::handle(Module::kStream);
  });
}
