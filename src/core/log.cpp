#include "core/crash.h"
#include "core/log.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <deque>
#include <mutex>
#include <share.h>
#include <io.h>

namespace it::core::log {
namespace {

constexpr size_t kMaxLines = 2000;

std::mutex g_mutex;
std::deque<Line> g_lines;
FILE* g_file = nullptr;

const char* LevelTag(Level l) {
  switch (l) {
    case Level::Debug: return "DBG";
    case Level::Info: return "INF";
    case Level::Warn: return "WRN";
    case Level::Error: return "ERR";
  }
  return "???";
}

}  // namespace

void Init(const std::wstring& path) {
  std::unique_lock lock(g_mutex);
  if (g_file) return;
  // No path: a copy of the game without a slot of its own (core/copy.h) keeps its lines in
  // memory only. (_wfsopen must not see an empty name: the CRT treats that as a fatal error.)
  if (path.empty()) return;
  g_file = _wfsopen(path.c_str(), L"w", _SH_DENYWR);
  if (!g_file) return;
  // Flush anything logged before the file was open.
  for (const auto& l : g_lines) std::fprintf(g_file, "%s\n", l.text.c_str());
  std::fflush(g_file);
  const bool installed = crash::Install(reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(g_file))));
  lock.unlock();
  if (installed) LOG_INFO("First-chance exception logging enabled (UTC)");
  else LOG_ERROR("First-chance exception logging failed");
}

void Write(Level level, const char* fmt, ...) {
  char msg[2048];
  va_list args;
  va_start(args, fmt);
  std::vsnprintf(msg, sizeof(msg), fmt, args);
  va_end(args);

  SYSTEMTIME t;
  GetLocalTime(&t);
  char line[2200];
  std::snprintf(line, sizeof(line), "%02u:%02u:%02u.%03u [%s] [%5lu] %s", t.wHour, t.wMinute,
                t.wSecond, t.wMilliseconds, LevelTag(level), GetCurrentThreadId(), msg);

  std::lock_guard lock(g_mutex);
  if (g_file) {
    std::fprintf(g_file, "%s\n", line);
    std::fflush(g_file);  // crash-safe: every line hits disk
  }
  g_lines.push_back({level, line});
  if (g_lines.size() > kMaxLines) g_lines.pop_front();
}

void ForEach(const std::function<void(const Line&)>& fn) {
  std::lock_guard lock(g_mutex);
  for (const auto& l : g_lines) fn(l);
}

size_t Count() {
  std::lock_guard lock(g_mutex);
  return g_lines.size();
}

}  // namespace it::core::log
