#pragma once
#include <cstdint>
#include <functional>
#include <string>

namespace it::core::log {

enum class Level : uint8_t { Debug, Info, Warn, Error };

struct Line {
  Level level;
  std::string text;  // already formatted, including timestamp
};

// Opens the log file (truncating). Safe to call once; Write() before Init() only buffers in memory.
// An empty path opens nothing: the lines stay in memory (the overlay's Log tab still shows them).
void Init(const std::wstring& path);
void Write(Level level, const char* fmt, ...);

// Visits the in-memory ring buffer (most recent kMaxLines) under the log lock.
// Keep the callback cheap: it blocks other threads that log.
void ForEach(const std::function<void(const Line&)>& fn);
size_t Count();

}  // namespace it::core::log

#define LOG_DEBUG(...) ::it::core::log::Write(::it::core::log::Level::Debug, __VA_ARGS__)
#define LOG_INFO(...) ::it::core::log::Write(::it::core::log::Level::Info, __VA_ARGS__)
#define LOG_WARN(...) ::it::core::log::Write(::it::core::log::Level::Warn, __VA_ARGS__)
#define LOG_ERROR(...) ::it::core::log::Write(::it::core::log::Level::Error, __VA_ARGS__)
