// What every exported function shares: one lock, one way to report an error,
// and one way to return a value of a type that is known only at run time.
#pragma once

#include <GenTL.h>

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <new>
#include <stdexcept>
#include <string>
#include <variant>

#include "gentl/producer.h"

namespace fault_lab {

// Leaves an exported function with this error code.
class Failure : public std::runtime_error {
 public:
  Failure(GenTL::GC_ERROR code, const std::string& message)
      : std::runtime_error(message), code_(code) {}
  GenTL::GC_ERROR code() const { return code_; }

 private:
  GenTL::GC_ERROR code_;
};

struct LastError {
  GenTL::GC_ERROR code = GenTL::GC_ERR_SUCCESS;
  std::string text;
};

// The last error of the calling thread.
LastError& last_error();

// Keeps the error for GCGetLastError, and returns its code.
GenTL::GC_ERROR remember(GenTL::GC_ERROR code, const char* text) noexcept;

// Runs the body, and turns an exception into an error code, because no
// exception may leave the library.
template <typename Body>
GenTL::GC_ERROR guard(Body&& body) noexcept {
  try {
    body();
    return GenTL::GC_ERR_SUCCESS;
  } catch (const Failure& failure) {
    return remember(failure.code(), failure.what());
  } catch (const std::bad_alloc&) {
    return remember(GenTL::GC_ERR_RESOURCE_EXHAUSTED, "out of memory");
  } catch (const std::exception& error) {
    return remember(GenTL::GC_ERR_ERROR, error.what());
  }
}

// The same with the lock, for a function that needs GCInitLib first.
template <typename Body>
GenTL::GC_ERROR locked(Body&& body) noexcept {
  return guard([&] {
    Producer& producer = Producer::instance();
    std::unique_lock<std::mutex> lock(producer.mutex);
    if (!producer.initialized) {
      throw Failure(GenTL::GC_ERR_NOT_INITIALIZED, "GCInitLib comes first");
    }
    producer.catch_up();
    body(producer, lock);
  });
}

// For a function that this producer does not have.
GenTL::GC_ERROR not_implemented(const char* function) noexcept;

// Throws when an application passes NULL for something that it has to pass.
template <typename T>
void require(const T* pointer, const char* name) {
  if (pointer == nullptr) {
    throw Failure(GenTL::GC_ERR_INVALID_PARAMETER,
                  std::string(name) + " is NULL");
  }
}

// Throws when the camera is disconnected.
void require_answer(const Producer& producer);

// Throws when a list of one entry has no entry with this index.
void require_only_index(std::uint32_t index);

// Tells a size apart from a number: on Linux both can be the same C++ type.
struct Size {
  std::size_t value;
};

using Info = std::variant<std::string, std::int32_t, std::uint32_t,
                          std::uint64_t, bool8_t, void*, Size>;

// Returns a value in the way of all the functions with Info in their name:
// without a buffer only the size, and an error when the buffer is too small.
void write_info(const Info& info, GenTL::INFO_DATATYPE* type, void* buffer,
                std::size_t* size);
void write_text(const std::string& text, char* buffer, std::size_t* size);

[[noreturn]] void unknown_command(int command);

}  // namespace fault_lab
