#include "core/copy.h"

#include <windows.h>

#include <mutex>

namespace it::core::copy {
namespace {

std::once_flag g_once;
int g_index = 0;

// Takes the first free slot. The handle is never closed: the mutex lives as long as the
// process does, and Windows removes it when the process ends (also after a crash).
void Claim() {
  for (int i = 1; i <= kMaxCopies; ++i) {
    SetLastError(0);
    const HANDLE h = CreateMutexW(nullptr, FALSE, MutexName(i).c_str());
    if (!h) continue;  // e.g. the name is held by another kind of object: try the next slot
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
      CloseHandle(h);
      continue;
    }
    g_index = i;
    return;
  }
}

}  // namespace

int Index() {
  std::call_once(g_once, Claim);
  return g_index;
}

bool OthersRunning() {
  const int own = Index();
  for (int i = 1; i <= kMaxCopies; ++i) {
    if (i == own) continue;
    const HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, MutexName(i).c_str());
    if (!h) continue;
    CloseHandle(h);
    return true;
  }
  return false;
}

}  // namespace it::core::copy
