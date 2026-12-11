#include "ue/ue.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <share.h>
#include <vector>

#include "core/log.h"
#include "core/pattern.h"
#include "ue/layout.h"
#include "ue/mem.h"
#include "ue/names.h"
#include "ue/objects.h"
#include "ue/reflection.h"

namespace it::ue {
namespace {

std::string g_status = "not started";
int g_attempts = 0;

// Logs code sites in .text that embed `addr` (or addr+4, i.e. .Num) as an absolute operand,
// with surrounding bytes. Used offline to derive byte signatures (docs/signatures.md).
void LogXrefs(const char* what, uintptr_t addr) {
  HMODULE exe = GetModuleHandleW(nullptr);
  const auto text = core::pattern::Section(exe, ".text");
  const auto* p = reinterpret_cast<const uint8_t*>(text.start);
  const auto base = reinterpret_cast<uintptr_t>(exe);
  int found = 0;
  for (size_t i = 16; i + 12 <= text.size && found < 12; ++i) {
    uint32_t v;
    std::memcpy(&v, p + i, 4);
    if (v != addr && v != addr + 4) continue;
    char hex[3 * 40 + 1] = {};
    char* h = hex;
    for (size_t k = i - 16; k < i + 12; ++k) h += std::snprintf(h, 4, "%02X ", p[k]);
    LOG_INFO("xref %s%s @RVA 0x%X: %s", what, v == addr ? "" : "+4",
             static_cast<unsigned>(text.start + i - base), hex);
    ++found;
  }
  LOG_INFO("xref %s: %d site(s) logged (operand at byte 16 of each dump)", what, found);
}

}  // namespace

bool Init() {
  if (Ready()) return true;
  ++g_attempts;
  const bool chatty = g_attempts == 1 || g_attempts % 10 == 0;

  const bool had_names = names::Ready();
  if (!names::Find()) {
    g_status = "searching GNames...";
    if (chatty) LOG_WARN("GNames not found yet (attempt %d)", g_attempts);
    return false;
  }
  if (!had_names) LogXrefs("GNames", names::Global());

  const bool had_objs = objects::Global() != 0;
  if (!objects::Find()) {
    g_status = "searching GObjects...";
    if (chatty) LOG_WARN("GObjects not found yet (attempt %d)", g_attempts);
    return false;
  }
  if (!had_objs) LogXrefs("GObjects", objects::Global());

  if (!objects::Calibrate()) {
    g_status = "calibrating UObject layout...";
    return false;
  }
  if (!reflection::Calibrate()) {
    g_status = "calibrating reflection (waiting for Engine classes)...";
    return false;
  }
  g_status = "ready";
  LOG_INFO("UE ready: %d names, %d objects", names::Count(), objects::Count());
  return true;
}

bool Ready() { return objects::Ready() && reflection::Ready(); }
std::string Status() { return g_status; }

int DumpNames(const std::wstring& path) {
  FILE* f = _wfsopen(path.c_str(), L"w", _SH_DENYWR);
  if (!f) return -1;
  const int n = names::Count();
  int written = 0;
  for (int i = 0; i < n; ++i) {
    const std::string s = names::Get(i);
    if (s.empty()) continue;
    std::fprintf(f, "[%7d] %s\n", i, s.c_str());
    ++written;
  }
  std::fclose(f);
  return written;
}

int DumpObjects(const std::wstring& path) {
  FILE* f = _wfsopen(path.c_str(), L"w", _SH_DENYWR);
  if (!f) return -1;
  const auto objs = objects::Snapshot();
  int written = 0;
  for (size_t i = 0; i < objs.size(); ++i) {
    if (!objs[i]) continue;
    std::fprintf(f, "[%7zu] %08X %s\n", i, static_cast<unsigned>(objs[i]),
                 objects::FullName(objs[i]).c_str());
    ++written;
  }
  std::fclose(f);
  return written;
}

int DumpClasses(const std::wstring& path) {
  const uintptr_t c_class = objects::FindByPath("Core.Class", "Class");
  if (!c_class) return -1;
  FILE* f = _wfsopen(path.c_str(), L"w", _SH_DENYWR);
  if (!f) return -1;
  std::fprintf(f, "// Class layouts from runtime reflection. Offsets are into the object.\n");
  std::fprintf(f, "// UObject: Index +0x%X Name +0x%X Class +0x%X Outer +0x%X\n\n", L().obj_index,
               L().obj_name, L().obj_class, L().obj_outer);
  int written = 0;
  for (uintptr_t obj : objects::Snapshot()) {
    if (!obj || objects::ClassOf(obj) != c_class) continue;
    const std::string name = objects::NameOf(obj);
    if (name.rfind("Default__", 0) == 0) continue;
    std::fprintf(f, "class %s : %s   // %s\n", objects::PathOf(obj).c_str(),
                 objects::NameOf(reflection::SuperOf(obj)).c_str(), name.c_str());
    std::vector<reflection::Prop> props;
    reflection::ForEachProp(obj, false, [&](const reflection::Prop& p) {
      props.push_back(p);
      return true;
    });
    std::sort(props.begin(), props.end(),
              [](const auto& a, const auto& b) { return a.offset < b.offset; });
    for (const auto& p : props)
      std::fprintf(f, "  +0x%04X  %4d  %-18s %s\n", p.offset, p.elem_size, p.type.c_str(),
                   p.name.c_str());
    std::fprintf(f, "\n");
    ++written;
  }
  std::fclose(f);
  return written;
}

}  // namespace it::ue
