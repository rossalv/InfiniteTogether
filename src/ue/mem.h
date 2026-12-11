#pragma once
#include <cstdint>

#include "core/safe_read.h"

// Tiny SEH-guarded readers for game memory (32-bit process: pointers are 4 bytes).
namespace it::ue {

inline uintptr_t RPtr(uintptr_t addr) {
  uintptr_t v = 0;
  core::SafeRead(addr, v);
  return v;
}
inline int32_t RI32(uintptr_t addr) {
  int32_t v = 0;
  core::SafeRead(addr, v);
  return v;
}

// Raw layout of a UE3 TArray<T> as it sits in memory.
struct TArrayRaw {
  uint32_t data;
  uint32_t num;
  uint32_t max;
};

}  // namespace it::ue
