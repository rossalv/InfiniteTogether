#include "core/safe_read.h"

#include <windows.h>

#include <cstring>

namespace it::core {
namespace {

constexpr DWORD kReadable = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ |
                            PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
constexpr int kCacheUses = 4096;  // re-query a cached region after this many hits

// Per-thread cache of the last readable region, so hot loops don't VirtualQuery every read.
thread_local uintptr_t t_base = 0;
thread_local uintptr_t t_end = 0;
thread_local int t_uses = 0;

}  // namespace

// IMPORTANT: BioShock Infinite installs its own first-chance exception handling (UE3 crash
// reporter), which turns ANY access violation into a "Fatal error!" dialog before our
// __except runs. So we must never fault: check every page with VirtualQuery first.
bool IsReadable(const void* ptr, size_t size) {
  auto a = reinterpret_cast<uintptr_t>(ptr);
  const uintptr_t end = a + size;
  if (a < 0x10000 || end < a) return false;
  while (a < end) {
    if (a >= t_base && a < t_end && t_uses < kCacheUses) {
      ++t_uses;
      a = t_end;
      continue;
    }
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(reinterpret_cast<LPCVOID>(a), &mbi, sizeof(mbi))) return false;
    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) ||
        !(mbi.Protect & kReadable))
      return false;
    t_base = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
    t_end = t_base + mbi.RegionSize;
    t_uses = 0;
    a = t_end;
  }
  return true;
}

bool SafeCopy(void* dst, const void* src, size_t size) {
  if (!src || !dst || !IsReadable(src, size)) return false;
  // Second line of defence only: the game's handler usually fires before this one.
  __try {
    std::memcpy(dst, src, size);
    return true;
  } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER
                                                               : EXCEPTION_CONTINUE_SEARCH) {
    return false;
  }
}

bool SafeWriteBytes(void* dst, const void* src, size_t size) {
  constexpr DWORD kWritable =
      PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
  auto a = reinterpret_cast<uintptr_t>(dst);
  const uintptr_t end = a + size;
  if (!src || a < 0x10000 || end < a) return false;
  while (a < end) {
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(reinterpret_cast<LPCVOID>(a), &mbi, sizeof(mbi))) return false;
    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) ||
        !(mbi.Protect & kWritable))
      return false;
    a = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
  }
  __try {
    std::memcpy(dst, src, size);
    return true;
  } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER
                                                               : EXCEPTION_CONTINUE_SEARCH) {
    return false;
  }
}

}  // namespace it::core
