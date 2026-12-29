#include "gentl/call.h"

#include <cstring>

namespace fault_lab {
namespace {

struct Bytes {
  GenTL::INFO_DATATYPE type;
  const void* data;
  std::size_t size;
};

struct ToBytes {
  Bytes operator()(const std::string& text) const {
    return {GenTL::INFO_DATATYPE_STRING, text.c_str(), text.size() + 1};
  }
  Bytes operator()(const std::int32_t& value) const {
    return {GenTL::INFO_DATATYPE_INT32, &value, sizeof value};
  }
  Bytes operator()(const std::uint32_t& value) const {
    return {GenTL::INFO_DATATYPE_UINT32, &value, sizeof value};
  }
  Bytes operator()(const std::uint64_t& value) const {
    return {GenTL::INFO_DATATYPE_UINT64, &value, sizeof value};
  }
  Bytes operator()(const bool8_t& value) const {
    return {GenTL::INFO_DATATYPE_BOOL8, &value, sizeof value};
  }
  Bytes operator()(void* const& value) const {
    return {GenTL::INFO_DATATYPE_PTR, static_cast<const void*>(&value),
            sizeof value};
  }
  Bytes operator()(const Size& size) const {
    return {GenTL::INFO_DATATYPE_SIZET, &size.value, sizeof size.value};
  }
};

void copy_out(const Bytes& bytes, void* buffer, std::size_t* size) {
  require(size, "piSize");
  const std::size_t capacity = *size;
  *size = bytes.size;
  if (buffer == nullptr) {
    return;
  }
  if (capacity < bytes.size) {
    throw Failure(GenTL::GC_ERR_BUFFER_TOO_SMALL, "the buffer is too small");
  }
  std::memcpy(buffer, bytes.data, bytes.size);
}

}  // namespace

LastError& last_error() {
  thread_local LastError error;
  return error;
}

GenTL::GC_ERROR remember(GenTL::GC_ERROR code, const char* text) noexcept {
  LastError& error = last_error();
  error.code = code;
  try {
    error.text = text;
  } catch (const std::exception&) {
    // Without memory for the text, GCGetLastError still returns the code.
    error.text.clear();
  }
  return code;
}

GenTL::GC_ERROR not_implemented(const char* function) noexcept {
  return locked([&](Producer&, auto&) {
    throw Failure(GenTL::GC_ERR_NOT_IMPLEMENTED,
                  std::string(function) + " is not implemented");
  });
}

void require_answer(const Producer& producer) {
  if (!producer.camera_answers()) {
    throw Failure(GenTL::GC_ERR_IO, "the camera does not answer");
  }
}

void require_only_index(std::uint32_t index) {
  if (index != 0) {
    throw Failure(GenTL::GC_ERR_INVALID_INDEX, "there is only index 0");
  }
}

void write_info(const Info& info, GenTL::INFO_DATATYPE* type, void* buffer,
                std::size_t* size) {
  const Bytes bytes = std::visit(ToBytes{}, info);
  if (type != nullptr) {
    *type = bytes.type;
  }
  copy_out(bytes, buffer, size);
}

void write_text(const std::string& text, char* buffer, std::size_t* size) {
  copy_out(ToBytes{}(text), buffer, size);
}

void unknown_command(int command) {
  throw Failure(GenTL::GC_ERR_NOT_IMPLEMENTED,
                "no information for command " + std::to_string(command));
}

}  // namespace fault_lab
