#pragma once
#include <cstddef>
#include <cstdint>

namespace it::core {

// True if every byte of [ptr, ptr+size) is committed, readable, non-guard memory.
bool IsReadable(const void* ptr, size_t size);

// Page-checked kernel copy for reading game memory that may be invalid. Returns false instead of
// faulting (the game's own exception handler turns faults into fatal errors).
bool SafeCopy(void* dst, const void* src, size_t size);

// Validated write into game memory: every page must be committed and writable (checked
// with VirtualQuery, no cache). GAME THREAD ONLY for UObject memory (see CLAUDE.md).
bool SafeWriteBytes(void* dst, const void* src, size_t size);

template <typename T>
bool SafeWrite(uintptr_t addr, const T& v) {
  return SafeWriteBytes(reinterpret_cast<void*>(addr), &v, sizeof(T));
}

template <typename T>
bool SafeRead(uintptr_t addr, T& out) {
  return SafeCopy(&out, reinterpret_cast<const void*>(addr), sizeof(T));
}

}  // namespace it::core
