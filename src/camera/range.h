#pragma once

#include <cstddef>
#include <cstdint>

namespace fault_lab {

// Whether all bytes at the address are between start and start + length.
// Written so that no address and no size can overflow.
constexpr bool is_inside(std::uint64_t address, std::size_t size,
                         std::uint64_t start, std::uint64_t length) {
  return address >= start && size <= length && address - start <= length - size;
}

}  // namespace fault_lab
