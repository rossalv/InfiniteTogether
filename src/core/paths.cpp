#include "core/paths.h"

namespace it::core::paths {
namespace {
HMODULE g_self = nullptr;

std::wstring ModulePath(HMODULE m) {
  std::wstring buf(MAX_PATH, L'\0');
  for (;;) {
    DWORD n = GetModuleFileNameW(m, buf.data(), static_cast<DWORD>(buf.size()));
    if (n == 0) return {};
    if (n < buf.size()) {
      buf.resize(n);
      return buf;
    }
    buf.resize(buf.size() * 2);
  }
}
}  // namespace

void SetModule(HMODULE self) { g_self = self; }
HMODULE Self() { return g_self; }

std::wstring SelfDir() {
  std::wstring p = ModulePath(g_self);
  auto pos = p.find_last_of(L"\\/");
  return pos == std::wstring::npos ? p : p.substr(0, pos);
}

std::wstring HostExePath() { return ModulePath(nullptr); }

std::wstring HostExeName() {
  std::wstring p = HostExePath();
  auto pos = p.find_last_of(L"\\/");
  return pos == std::wstring::npos ? p : p.substr(pos + 1);
}

std::string Narrow(const std::wstring& w) {
  if (w.empty()) return {};
  int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0,
                              nullptr, nullptr);
  std::string s(static_cast<size_t>(n), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), s.data(), n, nullptr,
                      nullptr);
  return s;
}

}  // namespace it::core::paths
