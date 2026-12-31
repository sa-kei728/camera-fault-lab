// The functions for the library itself and for the system, the outermost
// module.
#include <GenTL.h>

#include <filesystem>
#include <iostream>
#include <utility>

#include "gentl/call.h"
#include "gentl/producer.h"
#include "gentl/stay_loaded.h"

using namespace fault_lab;
using namespace GenTL;

namespace {

Info system_info(TL_INFO_CMD command) {
  switch (command) {
    case TL_INFO_ID:
      return kSystemId;
    case TL_INFO_VENDOR:
      return kVendor;
    case TL_INFO_MODEL:
    case TL_INFO_DISPLAYNAME:
      return kSystemName;
    case TL_INFO_VERSION:
      return kCameraVersion;
    case TL_INFO_TLTYPE:
      return TLTypeCustomName;
    case TL_INFO_NAME:
    case TL_INFO_PATHNAME:
      return kProducerFileName;
    case TL_INFO_CHAR_ENCODING:
      return std::int32_t{TL_CHAR_ENCODING_UTF8};
    case TL_INFO_GENTL_VER_MAJOR:
      return std::uint32_t{GenTLMajorVersion};
    case TL_INFO_GENTL_VER_MINOR:
      return std::uint32_t{GenTLMinorVersion};
    default:
      unknown_command(command);
  }
}

Info interface_info(INTERFACE_INFO_CMD command) {
  switch (command) {
    case INTERFACE_INFO_ID:
    case INTERFACE_INFO_DISPLAYNAME:
      return kInterfaceId;
    case INTERFACE_INFO_TLTYPE:
      return TLTypeCustomName;
    default:
      unknown_command(command);
  }
}

void require_interface_id(const char* id) {
  require(id, "sIfaceID");
  if (std::string(id) != kInterfaceId) {
    throw Failure(GC_ERR_INVALID_ID, "there is no interface with this ID");
  }
}

// Reads the settings and begins the log. An application may hide the text of an
// error: with Harvester, there is only no camera. So it is on the standard
// error, too.
void begin(Producer& producer) {
  try {
    Settings settings = producer.load_settings();
    const std::filesystem::path& log = settings.log;
    if (!log.empty() && !producer.log.open(log)) {
      throw SettingsError(settings.log_place + ": cannot write the log " +
                          log.u8string());
    }
    producer.settings = std::move(settings);
  } catch (const SettingsError& error) {
    std::cerr << kSystemId << ": " << error.what() << '\n';
    throw;
  }
}

}  // namespace

// This one works before GCInitLib.
GC_ERROR GC_CALLTYPE GenTL::GCGetInfo(TL_INFO_CMD command, INFO_DATATYPE* type,
                                      void* buffer, size_t* size) {
  return guard([&] { write_info(system_info(command), type, buffer, size); });
}

// This one does not become the last error itself, so that it can be repeated.
GC_ERROR GC_CALLTYPE GenTL::GCGetLastError(GC_ERROR* code, char* text,
                                           size_t* size) {
  const LastError kept = last_error();
  const GC_ERROR result = guard([&] {
    require(code, "piErrorCode");
    *code = kept.code;
    write_text(kept.text, text, size);
  });
  last_error() = kept;
  return result;
}

GC_ERROR GC_CALLTYPE GenTL::GCInitLib() {
  return guard([] {
    Producer& producer = Producer::instance();
    const std::lock_guard<std::mutex> lock(producer.mutex);
    if (producer.initialized) {
      throw Failure(GC_ERR_RESOURCE_IN_USE, "GCInitLib was called before");
    }
    stay_loaded();
    begin(producer);
    producer.initialized = true;
  });
}

GC_ERROR GC_CALLTYPE GenTL::GCCloseLib() {
  return locked([](Producer& producer, auto&) {
    producer.close_system();
    producer.log.close();
    producer.settings = Settings{};  // closes the video, too
    producer.initialized = false;
  });
}

GC_ERROR GC_CALLTYPE GenTL::TLOpen(TL_HANDLE* system) {
  return locked([&](Producer& producer, auto&) {
    require(system, "phTL");
    if (producer.system_open) {
      throw Failure(GC_ERR_RESOURCE_IN_USE, "the system is open");
    }
    producer.system_open = true;
    *system = Producer::handle(Module::kSystem);
  });
}

GC_ERROR GC_CALLTYPE GenTL::TLClose(TL_HANDLE system) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(system, Module::kSystem);
    producer.close_system();
  });
}

GC_ERROR GC_CALLTYPE GenTL::TLGetInfo(TL_HANDLE system, TL_INFO_CMD command,
                                      INFO_DATATYPE* type, void* buffer,
                                      size_t* size) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(system, Module::kSystem);
    write_info(system_info(command), type, buffer, size);
  });
}

// The interface is always there. It counts as a change only the first time.
GC_ERROR GC_CALLTYPE GenTL::TLUpdateInterfaceList(TL_HANDLE system,
                                                  bool8_t* changed,
                                                  uint64_t /*timeout*/) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(system, Module::kSystem);
    if (changed != nullptr) {
      *changed = !producer.interface_announced;
    }
    producer.interface_announced = true;
  });
}

GC_ERROR GC_CALLTYPE GenTL::TLGetNumInterfaces(TL_HANDLE system,
                                               uint32_t* count) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(system, Module::kSystem);
    require(count, "piNumIfaces");
    *count = 1;
  });
}

GC_ERROR GC_CALLTYPE GenTL::TLGetInterfaceID(TL_HANDLE system, uint32_t index,
                                             char* id, size_t* size) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(system, Module::kSystem);
    require_only_index(index);
    write_text(kInterfaceId, id, size);
  });
}

GC_ERROR GC_CALLTYPE GenTL::TLGetInterfaceInfo(TL_HANDLE system, const char* id,
                                               INTERFACE_INFO_CMD command,
                                               INFO_DATATYPE* type,
                                               void* buffer, size_t* size) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(system, Module::kSystem);
    require_interface_id(id);
    write_info(interface_info(command), type, buffer, size);
  });
}

GC_ERROR GC_CALLTYPE GenTL::TLOpenInterface(TL_HANDLE system, const char* id,
                                            IF_HANDLE* interface_handle) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(system, Module::kSystem);
    require_interface_id(id);
    require(interface_handle, "phIface");
    if (producer.interface_open) {
      throw Failure(GC_ERR_RESOURCE_IN_USE, "the interface is open");
    }
    producer.interface_open = true;
    *interface_handle = Producer::handle(Module::kInterface);
  });
}

GC_ERROR GC_CALLTYPE GenTL::IFGetInfo(IF_HANDLE interface_handle,
                                      INTERFACE_INFO_CMD command,
                                      INFO_DATATYPE* type, void* buffer,
                                      size_t* size) {
  return locked([&](Producer& producer, auto&) {
    producer.require_open(interface_handle, Module::kInterface);
    write_info(interface_info(command), type, buffer, size);
  });
}
