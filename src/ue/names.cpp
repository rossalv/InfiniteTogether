#include "ue/names.h"

#include <windows.h>

#include <cstring>
#include <vector>

#include "core/log.h"
#include "core/pattern.h"
#include "ue/mem.h"

namespace it::ue::names {
namespace {

uintptr_t g_global = 0;
int g_str_off = -1;  // offset of the string inside an FNameEntry
bool g_wide = false;

bool ReadString(uintptr_t at, bool wide, std::string& out) {
  uint8_t buf[256];
  size_t got = 0;
  for (size_t try_size : {size_t{256}, size_t{64}, size_t{16}}) {  // shrink near page ends
    if (core::SafeCopy(buf, reinterpret_cast<const void*>(at), try_size)) {
      got = try_size;
      break;
    }
  }
  if (!got) return false;
  out.clear();
  if (wide) {
    for (size_t i = 0; i + 1 < got; i += 2) {
      const uint16_t c = static_cast<uint16_t>(buf[i] | (buf[i + 1] << 8));
      if (!c) return true;
      out.push_back(c < 128 ? static_cast<char>(c) : '?');
    }
  } else {
    for (size_t i = 0; i < got; ++i) {
      if (!buf[i]) return true;
      out.push_back(static_cast<char>(buf[i]));
    }
  }
  return true;  // truncated, but usable
}

// Structural scan of the exe's .data section.
// GNames is a TArray<FNameEntry*> {Data, Num, Max} global. Entry 0 is always "None" and
// entry 1 a hardcoded property type name (UE3: "ByteProperty"). We don't know the
// FNameEntry layout of this fork, so we search the first 0x40 bytes of entry 0 for the
// string (ANSI or UTF-16) and confirm the same offset works for entry 1.
// This survives recompiles because it depends on data, not code bytes.
bool ScanData() {
  HMODULE exe = GetModuleHandleW(nullptr);
  const auto r = core::pattern::Section(exe, ".data");
  if (!r.size) {
    LOG_ERROR("GNames: exe has no .data section?");
    return false;
  }
  std::vector<uint8_t> snap(r.size);
  if (!core::SafeCopy(snap.data(), reinterpret_cast<const void*>(r.start), r.size)) {
    LOG_ERROR("GNames: could not snapshot .data");
    return false;
  }
  for (size_t i = 0; i + sizeof(TArrayRaw) <= r.size; i += 4) {
    TArrayRaw a;
    std::memcpy(&a, &snap[i], sizeof(a));
    if (a.num < 1000 || a.num > (1u << 22) || a.max < a.num || a.max > (1u << 23) ||
        a.data < 0x10000)
      continue;
    uint32_t e[2];
    if (!core::SafeCopy(e, reinterpret_cast<const void*>(uintptr_t{a.data}), sizeof(e)) || !e[0] ||
        !e[1])
      continue;
    uint8_t buf[0x50];
    if (!core::SafeCopy(buf, reinterpret_cast<const void*>(uintptr_t{e[0]}), sizeof(buf))) continue;

    for (int off = 0; off <= 0x40; ++off) {
      const bool ansi = std::memcmp(buf + off, "None", 5) == 0;
      const bool wide = !ansi && std::memcmp(buf + off, L"None", 10) == 0;
      if (!ansi && !wide) continue;
      std::string s1;
      if (!ReadString(e[1] + off, wide, s1)) continue;
      if (s1.size() < 8 || s1.compare(s1.size() - 8, 8, "Property") != 0) continue;

      g_global = r.start + i;
      g_str_off = off;
      g_wide = wide;
      LOG_INFO("GNames found (.data structural scan): global @%p (RVA 0x%X), %u names, "
               "string at entry+0x%X (%s), entry[1]=\"%s\"",
               reinterpret_cast<void*>(g_global),
               static_cast<unsigned>(g_global - reinterpret_cast<uintptr_t>(exe)), a.num, off,
               wide ? "UTF-16" : "ANSI", s1.c_str());
      return true;
    }
  }
  return false;
}

}  // namespace

bool Find() {
  if (g_global) return true;
  return ScanData();
}

bool Ready() { return g_global != 0; }
uintptr_t Global() { return g_global; }

int Count() {
  TArrayRaw a{};
  if (!g_global || !core::SafeRead(g_global, a)) return 0;
  return static_cast<int>(a.num);
}

std::string Get(int index) {
  TArrayRaw a{};
  if (!g_global || index < 0 || !core::SafeRead(g_global, a) || static_cast<uint32_t>(index) >= a.num)
    return {};
  const uintptr_t entry = RPtr(a.data + 4u * static_cast<uint32_t>(index));
  std::string s;
  if (!entry || !ReadString(entry + g_str_off, g_wide, s)) return {};
  return s;
}

}  // namespace it::ue::names
