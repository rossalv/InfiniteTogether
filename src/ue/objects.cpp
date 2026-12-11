#include "ue/objects.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <unordered_set>

#include "core/log.h"
#include "core/pattern.h"
#include "ue/layout.h"
#include "ue/mem.h"
#include "ue/names.h"

namespace it::ue {

Layout& L() {
  static Layout layout;
  return layout;
}

namespace objects {
namespace {

uintptr_t g_global = 0;
bool g_calibrated = false;
constexpr int kMaxObjOffset = 0x100;  // search window for UObject fields

// Structural scan of .data for GObjects = TArray<UObject*>.
// Signature-free invariants: every UObject starts with a vtable pointer into the exe's
// .rdata, and stores its own array index (UObject::Index) at a fixed offset. So for the
// real array, element k has the value k at that offset for all sampled k.
// Validates a candidate GObjects global. Returns the UObject::Index offset, or -1.
int Check(uintptr_t global, uint32_t* num_out) {
  HMODULE exe = GetModuleHandleW(nullptr);
  const auto rdata = core::pattern::Section(exe, ".rdata");
  TArrayRaw a{};
  if (!core::SafeRead(global, a) || a.num < 1000 || a.num > (1u << 22) || a.max < a.num ||
      a.max > (1u << 23) || a.data < 0x10000)
    return -1;
  uint32_t ptrs[64];
  if (!core::SafeCopy(ptrs, reinterpret_cast<const void*>(uintptr_t{a.data}), sizeof(ptrs)))
    return -1;
  int valid = 0;
  for (uint32_t p : ptrs) {
    uintptr_t vt = 0;
    if (p && core::SafeRead(p, vt) && vt >= rdata.start && vt < rdata.start + rdata.size) ++valid;
  }
  if (valid < 48) return -1;

  for (int off = 4; off < kMaxObjOffset; off += 4) {
    int checked = 0;
    bool ok = true;
    for (int k = 0; k < 64 && ok; ++k) {
      if (!ptrs[k]) continue;
      int32_t v = -1;
      ok = core::SafeRead(ptrs[k] + off, v) && v == k;
      ++checked;
    }
    if (ok && checked >= 48) {
      if (num_out) *num_out = a.num;
      return off;
    }
  }
  return -1;
}

void Adopt(uintptr_t global, int index_off, uint32_t num, const char* method) {
  g_global = global;
  L().obj_index = index_off;
  LOG_INFO("GObjects found (%s): global @%p (RVA 0x%X), %u objects, UObject::Index at +0x%X",
           method, reinterpret_cast<void*>(global),
           static_cast<unsigned>(global - reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))),
           num, index_off);
}

bool ScanData() {
  HMODULE exe = GetModuleHandleW(nullptr);
  const auto data = core::pattern::Section(exe, ".data");
  if (!data.size) return false;
  std::vector<uint8_t> snap(data.size);
  if (!core::SafeCopy(snap.data(), reinterpret_cast<const void*>(data.start), data.size))
    return false;

  uintptr_t best = 0;
  uint32_t best_num = 0;
  int best_index_off = -1;
  for (size_t i = 0; i + sizeof(TArrayRaw) <= data.size; i += 4) {
    TArrayRaw a;
    std::memcpy(&a, &snap[i], sizeof(a));
    if (a.num < 1000 || a.num > (1u << 22) || a.max < a.num || a.max > (1u << 23) ||
        a.data < 0x10000)
      continue;
    uint32_t num = 0;
    const int off = Check(data.start + i, &num);
    if (off >= 0 && num > best_num) {
      best = data.start + i;
      best_num = num;
      best_index_off = off;
    }
  }
  if (!best) return false;
  Adopt(best, best_index_off, best_num, ".data structural scan");
  return true;
}

// Byte signatures (docs/signatures.md; verified with tools/recon/sigtest.py). Both match many
// inlined copies; ResolveAbsOperand requires every copy to name the same global.
struct Sig {
  const char* name;
  const char* pattern;
  int operand;
};
constexpr Sig kSigs[] = {
    // Index >= 0 && Index < GObjects.Num() && GObjects(Index)->ObjectFlags & ...
    {"IndexCheck", "85 C9 78 ?? 3B 0D ?? ?? ?? ?? 7D ?? A1 ?? ?? ?? ?? 8B 04 88 F7 40 08", 13},
    // GObjects(Index) = NULL when an object is destroyed
    {"ClearSlot", "83 3D ?? ?? ?? ?? 00 75 ?? A1 ?? ?? ?? ?? 6A 01 C7 04 88 00 00 00 00", 10},
};

std::string RawName(uintptr_t obj, int name_off) {
  const int idx = RI32(obj + name_off);
  if (idx < 0 || idx >= names::Count()) return {};
  return names::Get(idx);
}

}  // namespace

bool Find() {
  if (g_global) return true;
  HMODULE exe = GetModuleHandleW(nullptr);
  for (const Sig& s : kSigs) {
    const uintptr_t addr = core::pattern::ResolveAbsOperand(exe, s.pattern, s.operand);
    if (!addr) {
      LOG_WARN("GObjects signature %s: no consistent match", s.name);
      continue;
    }
    uint32_t num = 0;
    const int off = Check(addr, &num);
    if (off < 0) continue;  // not populated yet, or the signature went stale
    char method[64];
    std::snprintf(method, sizeof(method), "signature %s", s.name);
    Adopt(addr, off, num, method);
    return true;
  }
  return ScanData();
}

uintptr_t Global() { return g_global; }

int Count() {
  TArrayRaw a{};
  if (!g_global || !core::SafeRead(g_global, a)) return 0;
  return static_cast<int>(a.num);
}

uintptr_t At(int index) {
  TArrayRaw a{};
  if (!g_global || index < 0 || !core::SafeRead(g_global, a) || static_cast<uint32_t>(index) >= a.num)
    return 0;
  return RPtr(a.data + 4u * static_cast<uint32_t>(index));
}

std::vector<uintptr_t> Snapshot() {
  TArrayRaw a{};
  if (!g_global || !core::SafeRead(g_global, a) || !a.num) return {};
  std::vector<uintptr_t> v(a.num);
  if (!core::SafeCopy(v.data(), reinterpret_cast<const void*>(uintptr_t{a.data}),
                      a.num * sizeof(uintptr_t)))
    return {};
  return v;
}

bool IsValid(uintptr_t obj) {
  if (!obj || L().obj_index < 0) return false;
  return At(RI32(obj + L().obj_index)) == obj;
}

uintptr_t ClassOf(uintptr_t obj) { return obj && L().obj_class >= 0 ? RPtr(obj + L().obj_class) : 0; }
uintptr_t OuterOf(uintptr_t obj) { return obj && L().obj_outer >= 0 ? RPtr(obj + L().obj_outer) : 0; }

uintptr_t Outermost(uintptr_t obj) {
  for (int i = 0; i < 32 && obj; ++i) {
    const uintptr_t o = OuterOf(obj);
    if (!o) return obj;
    obj = o;
  }
  return obj;
}

std::string NameOf(uintptr_t obj) {
  if (!obj || L().obj_name < 0) return {};
  std::string s = RawName(obj, L().obj_name);
  const int number = RI32(obj + L().obj_name + 4);
  if (number > 0 && number < 0x1000000) s += "_" + std::to_string(number - 1);
  return s;
}

std::string PathOf(uintptr_t obj) {
  std::string path = NameOf(obj);
  uintptr_t o = OuterOf(obj);
  for (int i = 0; i < 32 && o; ++i, o = OuterOf(o)) path = NameOf(o) + "." + path;
  return path;
}

std::string FullName(uintptr_t obj) {
  if (!obj) return "None";
  return NameOf(ClassOf(obj)) + " " + PathOf(obj);
}

uintptr_t FindByPath(const char* path, const char* class_name) {
  const char* dot = std::strrchr(path, '.');
  const std::string leaf = dot ? dot + 1 : path;
  for (uintptr_t p : Snapshot()) {
    if (!p || NameOf(p) != leaf) continue;
    if (class_name && NameOf(ClassOf(p)) != class_name) continue;
    if (PathOf(p) == path) return p;
  }
  return 0;
}

// Discovers Name, Class and Outer offsets using facts that hold in every UE3 build:
//  - The Core package's early objects are named Core/Object/Class/Field/Struct/...
//  - The object named "Class" (Core.Class) is its own class.
//  - The class object named "Object" has outer "Core".
bool Calibrate() {
  if (g_calibrated) return true;
  if (!g_global || !names::Ready()) return false;
  Layout& l = L();
  const std::vector<uintptr_t> objs = Snapshot();
  if (objs.size() < 1000) return false;
  const size_t sample = std::min<size_t>(objs.size(), 8000);
  const std::unordered_set<uintptr_t> all(objs.begin(), objs.end());
  const int name_count = names::Count();

  // --- Name: offset whose FName resolves to the most DISTINCT well-known class names.
  // Counting distinct names (not hits) matters: small ints like 1 or 4 are common in other
  // fields and resolve to hardcoded names ("ByteProperty", "FloatProperty"), which would
  // otherwise outscore the real Name field. Verified live: Name is at +0x18 on CL 29795.
  static const std::unordered_set<std::string> kKnown = {
      "Object", "Class", "Field", "Struct", "State", "Function", "Package", "Enum", "Const",
      "Property", "TextBuffer", "System", "Subsystem", "Commandlet", "Interface", "Actor",
      "Pawn", "Controller", "PlayerController", "Info", "GameInfo", "Level", "World"};
  int best_name = -1, best_score = 0;
  for (int o = 4; o < kMaxObjOffset; o += 4) {
    if (o == l.obj_index) continue;
    std::unordered_set<std::string> seen;
    for (size_t i = 0; i < sample; ++i) {
      if (!objs[i]) continue;
      const int idx = RI32(objs[i] + o);
      if (idx <= 0 || idx >= name_count) continue;
      std::string n = names::Get(idx);
      if (kKnown.count(n)) seen.insert(std::move(n));
    }
    const int score = static_cast<int>(seen.size());
    if (score > best_score) {
      best_score = score;
      best_name = o;
    }
  }
  if (best_score < 5) {
    static int warned = 0;
    if (warned++ < 3) LOG_WARN("Calibrate: UObject::Name not found yet (best score %d)", best_score);
    return false;
  }
  l.obj_name = best_name;

  // --- Class: pointer into GObjects for ~all objects, and Core.Class is its own class.
  int best_class = -1;
  for (int o = 4; o < kMaxObjOffset; o += 4) {
    if (o == l.obj_index || o == l.obj_name || o == l.obj_name + 4) continue;
    size_t in_set = 0, nonnull = 0;
    for (size_t i = 0; i < sample; ++i) {
      if (!objs[i]) continue;
      ++nonnull;
      if (all.count(RPtr(objs[i] + o))) ++in_set;
    }
    if (nonnull == 0 || in_set * 100 < nonnull * 95) continue;
    bool self_class = false;
    for (size_t i = 0; i < objs.size() && !self_class; ++i)
      if (objs[i] && RPtr(objs[i] + o) == objs[i] && RawName(objs[i], l.obj_name) == "Class")
        self_class = true;
    if (self_class) {
      best_class = o;
      break;
    }
  }
  if (best_class < 0) {
    LOG_WARN("Calibrate: UObject::Class not found (Name was +0x%X, score %d)", l.obj_name,
             best_score);
    return false;
  }
  l.obj_class = best_class;

  // --- Outer: for the class object "Object", outer is the package "Core" (whose outer is null).
  int best_outer = -1;
  for (int o = 4; o < kMaxObjOffset && best_outer < 0; o += 4) {
    if (o == l.obj_index || o == l.obj_name || o == l.obj_name + 4 || o == l.obj_class) continue;
    for (size_t i = 0; i < objs.size(); ++i) {
      const uintptr_t p = objs[i];
      if (!p || RawName(p, l.obj_name) != "Object") continue;
      if (RawName(RPtr(p + l.obj_class), l.obj_name) != "Class") continue;
      const uintptr_t outer = RPtr(p + o);
      if (all.count(outer) && RawName(outer, l.obj_name) == "Core" && RPtr(outer + o) == 0) {
        best_outer = o;
        break;
      }
    }
  }
  if (best_outer < 0) {
    LOG_WARN("Calibrate: UObject::Outer not found");
    return false;
  }
  l.obj_outer = best_outer;

  g_calibrated = true;
  LOG_INFO("UObject layout: Index +0x%X, Name +0x%X (score %d), Class +0x%X, Outer +0x%X",
           l.obj_index, l.obj_name, best_score, l.obj_class, l.obj_outer);
  return true;
}

bool Ready() { return g_global && g_calibrated; }

}  // namespace objects
}  // namespace it::ue
