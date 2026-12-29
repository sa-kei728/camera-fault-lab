// The functions for ports. Each module has one with a description, but only the
// port of the camera itself has registers.
#include <GenTL.h>

#include <cstring>
#include <sstream>

#include "camera/range.h"
#include "gentl/call.h"
#include "gentl/module_description.h"
#include "gentl/producer.h"

using namespace fault_lab;
using namespace GenTL;

namespace {

Info port_info(Module module, PORT_INFO_CMD command) {
  switch (command) {
    case PORT_INFO_ID:
      return names(module).id;
    case PORT_INFO_VENDOR:
      return kVendor;
    case PORT_INFO_MODEL:
      return kModel;
    case PORT_INFO_TLTYPE:
      return TLTypeCustomName;
    case PORT_INFO_MODULE:
      return names(module).type;
    case PORT_INFO_LITTLE_ENDIAN:
    case PORT_INFO_ACCESS_READ:
      return bool8_t{true};
    case PORT_INFO_BIG_ENDIAN:
    case PORT_INFO_ACCESS_NA:
    case PORT_INFO_ACCESS_NI:
      return bool8_t{false};
    case PORT_INFO_ACCESS_WRITE:
      return bool8_t{module == Module::kRemoteDevice};
    case PORT_INFO_VERSION:
      return kCameraVersion;
    case PORT_INFO_PORTNAME:
      return names(module).port;
    default:
      unknown_command(command);
  }
}

std::string description(const Producer& producer, Module module) {
  return module == Module::kRemoteDevice ? producer.camera->description()
                                         : make_module_description(module);
}

// The form is local:<file name>;<address>;<size>, with both numbers in hex.
std::string url(Module module, std::size_t description_size) {
  std::ostringstream text;
  text << "local:" << names(module).description_file << ';' << std::hex
       << kDescriptionAddress << ';' << description_size;
  return text.str();
}

Info url_info(const Producer& producer, Module module, URL_INFO_CMD command) {
  const std::size_t description_size = description(producer, module).size();
  switch (command) {
    case URL_INFO_URL:
      return url(module, description_size);
    case URL_INFO_SCHEMA_VER_MAJOR:
    case URL_INFO_SCHEMA_VER_MINOR:
      return std::int32_t{1};
    case URL_INFO_FILE_REGISTER_ADDRESS:
      return kDescriptionAddress;
    case URL_INFO_FILE_SIZE:
      return std::uint64_t{description_size};
    case URL_INFO_SCHEME:
      return std::int32_t{URL_SCHEME_LOCAL};
    case URL_INFO_FILENAME:
      return names(module).description_file;
    default:
      unknown_command(command);
  }
}

// Reads from a module other than the camera, which has only a description.
Access read_module(Module module, std::uint64_t address, void* out,
                   std::size_t size) {
  const std::string text = make_module_description(module);
  if (!is_inside(address, size, kDescriptionAddress, text.size())) {
    return Access::kInvalidAddress;
  }
  std::memcpy(out, text.data() + (address - kDescriptionAddress), size);
  return Access::kOk;
}

void require_done(Access access) {
  switch (access) {
    case Access::kOk:
      return;
    case Access::kInvalidAddress:
      throw Failure(GC_ERR_INVALID_ADDRESS, "there is no register here");
    case Access::kNotWritable:
      throw Failure(GC_ERR_ACCESS_DENIED, "the register is read-only");
    case Access::kInvalidValue:
      throw Failure(GC_ERR_INVALID_VALUE, "the feature has no such value");
    case Access::kLocked:
      throw Failure(GC_ERR_ACCESS_DENIED, "not during an acquisition");
  }
}

}  // namespace

GC_ERROR GC_CALLTYPE GenTL::GCGetPortInfo(PORT_HANDLE port,
                                          PORT_INFO_CMD command,
                                          INFO_DATATYPE* type, void* buffer,
                                          size_t* size) {
  return locked([&](Producer& producer, auto&) {
    write_info(port_info(producer.module(port), command), type, buffer, size);
  });
}

GC_ERROR GC_CALLTYPE GenTL::GCReadPort(PORT_HANDLE port, uint64_t address,
                                       void* buffer, size_t* size) {
  return locked([&](Producer& producer, auto&) {
    const Module module = producer.module(port);
    require(buffer, "pBuffer");
    require(size, "piSize");
    if (module != Module::kRemoteDevice) {
      require_done(read_module(module, address, buffer, *size));
      return;
    }
    require_answer(producer);
    require_done(producer.camera->read(address, buffer, *size));
  });
}

GC_ERROR GC_CALLTYPE GenTL::GCWritePort(PORT_HANDLE port, uint64_t address,
                                        const void* buffer, size_t* size) {
  return locked([&](Producer& producer, auto&) {
    if (producer.module(port) != Module::kRemoteDevice) {
      throw Failure(GC_ERR_ACCESS_DENIED, "this module has no registers");
    }
    require(buffer, "pBuffer");
    require(size, "piSize");
    require_answer(producer);
    const bool was_acquiring = producer.acquiring();
    require_done(producer.camera->write(address, buffer, *size));
    if (!was_acquiring && producer.acquiring()) {
      producer.restart();
    }
    // AcquisitionStart may be what EventGetData waits for.
    producer.changed.notify_all();
  });
}

GC_ERROR GC_CALLTYPE GenTL::GCGetNumPortURLs(PORT_HANDLE port,
                                             uint32_t* count) {
  return locked([&](Producer& producer, auto&) {
    producer.module(port);
    require(count, "piNumURLs");
    *count = 1;
  });
}

GC_ERROR GC_CALLTYPE GenTL::GCGetPortURLInfo(PORT_HANDLE port, uint32_t index,
                                             URL_INFO_CMD command,
                                             INFO_DATATYPE* type, void* buffer,
                                             size_t* size) {
  return locked([&](Producer& producer, auto&) {
    const Module module = producer.module(port);
    require_only_index(index);
    write_info(url_info(producer, module, command), type, buffer, size);
  });
}
