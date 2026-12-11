#pragma once
#include <cstddef>
#include <cstdint>

namespace it::core {

// SEH-guarded memcpy for reading game memory that may be invalid. Returns false on fault.
bool SafeCopy(void* dst, const void* src, size_t size);

template <typename T>
bool SafeRead(uintptr_t addr, T& out) {
  return SafeCopy(&out, reinterpret_cast<const void*>(addr), sizeof(T));
}

}  // namespace it::core
