#include "core/crash.h"

#include <windows.h>
#include <psapi.h>

namespace it::core::crash {
namespace {

HANDLE g_file;
DWORD g_host, g_host_size;
std::atomic_flag g_busy{};

// No CRT formatting, heap, log mutex, loader traversal or reads from faulting addresses.
struct Record {
  char data[768];
  DWORD size;

  void Add(const char* s) {
    while (*s && size < sizeof(data)) data[size++] = *s++;
  }
  void Number(DWORD n, unsigned width = 1, unsigned base = 10) {
    char digits[16];
    unsigned count = 0;
    do {
      digits[count++] = "0123456789ABCDEF"[n % base];
      n /= base;
    } while (n || count < width);
    while (count) data[size++] = digits[--count];
  }
  void Hex(DWORD n) {
    Add("0x");
    Number(n, 8, 16);
  }
};

Record g_line;
WCHAR g_path[1024];

const char* Role(DWORD tid) {
  if (tid == game) return "game";
  if (tid == render) return "render";
  if (tid == sampler) return "sampler";
  if (tid == network) return "net";
  if (tid == init) return "init";
  return "other";
}

void Location(void* pc) {
  MEMORY_BASIC_INFORMATION info{};
  if (!VirtualQuery(pc, &info, sizeof(info))) return g_line.Add("unknown");
  const DWORD len = info.Type == MEM_IMAGE
      ? GetMappedFileNameW(GetCurrentProcess(), pc, g_path, ARRAYSIZE(g_path)) : 0;
  if (len && len < ARRAYSIZE(g_path)) {
    DWORD start = len;
    while (start && g_path[start - 1] != L'\\') --start;
    for (DWORD i = start; i < len && i - start < 255; ++i) {
      const WCHAR c = g_path[i];
      g_line.data[g_line.size++] = c >= 32 && c < 127 ? static_cast<char>(c) : '?';
    }
  } else {
    g_line.Add("base=");
    g_line.Hex(reinterpret_cast<DWORD>(info.AllocationBase));
  }
  g_line.Add("+");
  g_line.Hex(reinterpret_cast<DWORD>(pc) - reinterpret_cast<DWORD>(info.AllocationBase));
}

LONG CALLBACK Observe(EXCEPTION_POINTERS* e) {
  const auto& ex = *e->ExceptionRecord;
  // Ignore routine C++ throws, debugger notifications and guard page stack growth.
  if ((ex.ExceptionCode >> 30) != 3 || ex.ExceptionCode == 0xE06D7363 ||
      g_busy.test_and_set()) return EXCEPTION_CONTINUE_SEARCH;
  const DWORD saved = GetLastError();
  const DWORD tid = GetCurrentThreadId();
  SYSTEMTIME t;
  GetSystemTime(&t);
  auto& line = g_line;
  line.size = 0;
  line.Number(t.wHour, 2);
  line.Add(":");
  line.Number(t.wMinute, 2);
  line.Add(":");
  line.Number(t.wSecond, 2);
  line.Add(".");
  line.Number(t.wMilliseconds, 3);
  line.Add("Z [ERR] [");
  line.Number(tid);
  line.Add("] first-chance role=");
  line.Add(Role(tid));
  line.Add(" code=");
  line.Hex(ex.ExceptionCode);
  line.Add(" address=");
  line.Hex(reinterpret_cast<DWORD>(ex.ExceptionAddress));
  line.Add(" module=");
  Location(ex.ExceptionAddress);
  // x86: capture only code locations in the host image. A leaf function can
  // save registers before the return address. These are candidates, not a backtrace.
  if (ex.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && ex.NumberParameters >= 2) {
    line.Add(" access=");
    line.Hex(ex.ExceptionInformation[1]);
    DWORD words[32];
    SIZE_T copied = 0;
    if (ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(e->ContextRecord->Esp),
                          words, sizeof(words), &copied) && copied == sizeof(words)) {
      int found = 0;
      for (DWORD i = 0; i < ARRAYSIZE(words) && found < 8; ++i) {
        if (words[i] - g_host >= g_host_size) continue;
        line.Add(" stack[");
        line.Number(i);
        line.Add("]=exe+");
        line.Hex(words[i] - g_host);
        ++found;
      }
    }
  }
  line.Add(" last=");
  line.Add(last.load());
  line.Add("\r\n");
  DWORD written;
  WriteFile(g_file, line.data, line.size, &written, nullptr);
  SetLastError(saved);
  g_busy.clear();
  return EXCEPTION_CONTINUE_SEARCH;
}

}  // namespace

bool Install(void* file) {
  g_file = file;
  MODULEINFO info{};
  if (GetModuleInformation(GetCurrentProcess(), GetModuleHandleW(nullptr), &info, sizeof(info))) {
    g_host = reinterpret_cast<DWORD>(info.lpBaseOfDll);
    g_host_size = info.SizeOfImage;
  }
  return AddVectoredExceptionHandler(1, Observe) != nullptr;
}

}  // namespace it::core::crash
