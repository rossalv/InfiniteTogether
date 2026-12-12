#include "ue/names.h"

#include <windows.h>

#include <cstdio>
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
    if (TryAt(r.start + i, ".data structural scan")) return true;
  }
  return false;
}

// Byte signatures (see docs/signatures.md); verified with tools/recon/sigtest.py.
// Each yields the address of the GNames TArray as an absolute operand.
struct Sig {
  const char* name;
  const char* pattern;
  int operand;
};
constexpr Sig kSigs[] = {
    // FName::IsValid(): Index >= 0 && Index < Names.Num() && Names(Index) != NULL
    {"FNameIsValid", "8B 0A 85 C9 78 ?? 3B 0D ?? ?? ?? ?? 7D ?? A1 ?? ?? ?? ?? 83 3C 88 00", 15},
    // FName::Init(): grows Names (mov eax,[Names.Num]; mov edx,eax; mov edi,[Names.Data])
    {"FNameInit", "A1 ?? ?? ?? ?? 8B D0 8B 3D ?? ?? ?? ?? 89 1C 8D", 9},
};

}  // namespace

bool TryAt(uintptr_t global, const char* method) {
  TArrayRaw a{};
  if (!core::SafeRead(global, a) || a.num < 1000 || a.num > (1u << 22) || a.max < a.num ||
      a.data < 0x10000)
    return false;
  uint32_t e[2];
  if (!core::SafeCopy(e, reinterpret_cast<const void*>(uintptr_t{a.data}), sizeof(e)) || !e[0] ||
      !e[1])
    return false;
  uint8_t buf[0x50];
  if (!core::SafeCopy(buf, reinterpret_cast<const void*>(uintptr_t{e[0]}), sizeof(buf)))
    return false;

  for (int off = 0; off <= 0x40; ++off) {
    const bool ansi = std::memcmp(buf + off, "None", 5) == 0;
    const bool wide = !ansi && std::memcmp(buf + off, L"None", 10) == 0;
    if (!ansi && !wide) continue;
    std::string s1;
    if (!ReadString(e[1] + off, wide, s1)) continue;
    if (s1.size() < 8 || s1.compare(s1.size() - 8, 8, "Property") != 0) continue;

    g_global = global;
    g_str_off = off;
    g_wide = wide;
    LOG_INFO("GNames found (%s): global @%p (RVA 0x%X), %u names, string at entry+0x%X (%s), "
             "entry[1]=\"%s\"",
             method, reinterpret_cast<void*>(g_global),
             static_cast<unsigned>(g_global - reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))),
             a.num, off, wide ? "UTF-16" : "ANSI", s1.c_str());
    return true;
  }
  return false;
}

bool Find() {
  if (g_global) return true;
  HMODULE exe = GetModuleHandleW(nullptr);
  for (const Sig& s : kSigs) {
    const uintptr_t addr = core::pattern::ResolveAbsOperand(exe, s.pattern, s.operand);
    if (!addr) {
      LOG_WARN("GNames signature %s: no consistent match", s.name);
      continue;
    }
    char method[64];
    std::snprintf(method, sizeof(method), "signature %s", s.name);
    if (TryAt(addr, method)) return true;
    // Resolved but the array isn't populated yet (early startup) or the sig went stale.
  }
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

int IndexOf(const char* name) {
  const int n = Count();
  for (int i = 0; i < n; ++i)
    if (Get(i) == name) return i;
  return -1;
}

}  // namespace it::ue::names
