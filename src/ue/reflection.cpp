#include "ue/reflection.h"

#include <bit>

#include "core/log.h"
#include "core/safe_read.h"
#include "ue/layout.h"
#include "ue/mem.h"
#include "ue/objects.h"

namespace it::ue::reflection {
namespace {

bool g_ready = false;
constexpr int kMaxStructOffset = 0x100;
constexpr int kMaxChain = 10000;

bool EndsWith(const std::string& s, const char* suffix) {
  const size_t n = std::char_traits<char>::length(suffix);
  return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
}

// Length of the Next-chain starting at `first` if every element is a live object whose
// Outer is `owner` and the chain ends in null; -1 otherwise.
int ChainLength(uintptr_t first, int next_off, uintptr_t owner) {
  int n = 0;
  for (uintptr_t cur = first; cur; cur = RPtr(cur + next_off)) {
    if (n >= kMaxChain || !objects::IsValid(cur) || objects::OuterOf(cur) != owner) return -1;
    ++n;
  }
  return n;
}

uintptr_t FindChild(uintptr_t cls, const char* name) {
  for (uintptr_t f = ChildrenOf(cls); f; f = NextOf(f))
    if (objects::NameOf(f) == name) return f;
  return 0;
}

}  // namespace

uintptr_t SuperOf(uintptr_t s) { return s && L().struct_super >= 0 ? RPtr(s + L().struct_super) : 0; }
uintptr_t ChildrenOf(uintptr_t s) {
  return s && L().struct_children >= 0 ? RPtr(s + L().struct_children) : 0;
}
uintptr_t NextOf(uintptr_t f) { return f && L().field_next >= 0 ? RPtr(f + L().field_next) : 0; }

bool IsA(uintptr_t cls, uintptr_t base) {
  for (int i = 0; i < 64 && cls; ++i, cls = SuperOf(cls))
    if (cls == base) return true;
  return false;
}

// Uses facts that hold in every UE3 build:
//  - SuperField chain: Class -> State -> Struct -> Field -> Object -> null.
//  - Children/Next: Engine.Actor's fields form a null-terminated list, all with Outer == Actor.
//  - Actor.Rotation (FRotator) is declared right after Actor.Location (FVector, 12 bytes),
//    so Offset(Rotation) - Offset(Location) == 12, and both ElementSize == 12.
bool Calibrate() {
  if (g_ready) return true;
  if (!objects::Ready()) return false;
  Layout& l = L();

  const uintptr_t c_object = objects::FindByPath("Core.Object", "Class");
  const uintptr_t c_field = objects::FindByPath("Core.Field", "Class");
  const uintptr_t c_struct = objects::FindByPath("Core.Struct", "Class");
  const uintptr_t c_state = objects::FindByPath("Core.State", "Class");
  const uintptr_t c_class = objects::FindByPath("Core.Class", "Class");
  const uintptr_t c_actor = objects::FindByPath("Engine.Actor", "Class");
  if (!c_object || !c_field || !c_struct || !c_state || !c_class || !c_actor) {
    static int warned = 0;
    if (warned++ < 3) LOG_WARN("Reflection: core classes not all loaded yet (Object %p Field %p Struct %p State %p "
             "Class %p Actor %p)", (void*)c_object, (void*)c_field, (void*)c_struct,
             (void*)c_state, (void*)c_class, (void*)c_actor);
    return false;
  }

  // --- SuperField
  for (int o = 4; o < kMaxStructOffset && l.struct_super < 0; o += 4) {
    if (RPtr(c_field + o) == c_object && RPtr(c_struct + o) == c_field &&
        RPtr(c_state + o) == c_struct && RPtr(c_class + o) == c_state && RPtr(c_object + o) == 0)
      l.struct_super = o;
  }
  if (l.struct_super < 0) {
    LOG_WARN("Reflection: SuperField not found");
    return false;
  }

  // --- Children + Next (choose the pair giving the longest valid chain on Actor)
  int best_len = 0, best_ch = -1, best_nx = -1;
  for (int ch = 4; ch < kMaxStructOffset; ch += 4) {
    const uintptr_t first = RPtr(c_actor + ch);
    if (!objects::IsValid(first) || objects::OuterOf(first) != c_actor) continue;
    for (int nx = 4; nx < kMaxStructOffset; nx += 4) {
      const int len = ChainLength(first, nx, c_actor);
      if (len > best_len) {
        best_len = len;
        best_ch = ch;
        best_nx = nx;
      }
    }
  }
  if (best_len < 20) {
    LOG_WARN("Reflection: Children/Next not found (best chain %d)", best_len);
    return false;
  }
  l.struct_children = best_ch;
  l.field_next = best_nx;

  // --- UProperty::Offset / ElementSize via Actor's location/rotation pair.
  // Stock UE3 calls them Location/Rotation. Infinite (CL 29795) has no script-visible
  // Location; it exposes XPrivateLocalLocation/XPrivateLocalRotation instead (verified live:
  // Offset field +0x48, ElementSize +0x30, values 0x44/0x50).
  uintptr_t p_loc = FindChild(c_actor, "Location");
  uintptr_t p_rot = FindChild(c_actor, "Rotation");
  if (!p_loc || !p_rot) {
    p_loc = FindChild(c_actor, "XPrivateLocalLocation");
    p_rot = FindChild(c_actor, "XPrivateLocalRotation");
  }
  if (!p_loc || !p_rot) {
    static int warned = 0;
    if (warned++ < 3) LOG_WARN("Reflection: Actor.Location/Rotation not found (%p %p)", (void*)p_loc, (void*)p_rot);
    return false;
  }
  int candidates = 0;
  for (int o = 4; o < kMaxStructOffset; o += 4) {
    const int lo = RI32(p_loc + o), ro = RI32(p_rot + o);
    if (ro - lo != 12 || lo <= 0 || lo >= 0x10000) continue;
    // Every property of Actor must have a plausible offset at this slot.
    int props = 0, plausible = 0;
    for (uintptr_t f = ChildrenOf(c_actor); f; f = NextOf(f)) {
      if (!EndsWith(objects::NameOf(objects::ClassOf(f)), "Property")) continue;
      ++props;
      const int v = RI32(f + o);
      if (v >= 0 && v < 0x10000) ++plausible;
    }
    if (props == 0 || plausible != props) continue;
    ++candidates;
    if (l.prop_offset < 0) l.prop_offset = o;
  }
  for (int o = 4; o < kMaxStructOffset && l.prop_elem_size < 0; o += 4)
    if (o != l.prop_offset && RI32(p_loc + o) == 12 && RI32(p_rot + o) == 12) l.prop_elem_size = o;
  if (l.prop_offset < 0) {
    LOG_WARN("Reflection: UProperty::Offset not found");
    return false;
  }

  g_ready = true;
  LOG_INFO("Struct layout: SuperField +0x%X, Children +0x%X, Next +0x%X (Actor has %d fields)",
           l.struct_super, l.struct_children, l.field_next, best_len);
  LOG_INFO("Property layout: Offset +0x%X (%d candidate(s)), ElementSize +0x%X; "
           "Actor.Location @+0x%X, Actor.Rotation @+0x%X",
           l.prop_offset, candidates, l.prop_elem_size, RI32(p_loc + l.prop_offset),
           RI32(p_rot + l.prop_offset));
  return true;
}

bool Ready() { return g_ready; }

void ForEachProp(uintptr_t cls, bool include_super, const std::function<bool(const Prop&)>& fn) {
  for (int depth = 0; cls && depth < 64; ++depth, cls = include_super ? SuperOf(cls) : 0) {
    int n = 0;
    for (uintptr_t f = ChildrenOf(cls); f && n < kMaxChain; f = NextOf(f), ++n) {
      Prop p;
      p.type = objects::NameOf(objects::ClassOf(f));
      if (!EndsWith(p.type, "Property")) continue;
      p.ptr = f;
      p.name = objects::NameOf(f);
      p.offset = RI32(f + L().prop_offset);
      p.elem_size = L().prop_elem_size >= 0 ? RI32(f + L().prop_elem_size) : 0;
      if (!fn(p)) return;
    }
  }
}

bool FindProp(uintptr_t cls, const char* name, Prop& out) {
  bool found = false;
  ForEachProp(cls, true, [&](const Prop& p) {
    if (p.name != name) return true;
    out = p;
    found = true;
    return false;
  });
  return found;
}

namespace {
bool ClassNamed(uintptr_t o, const char* name) {
  return o && objects::IsValid(o) && objects::NameOf(objects::ClassOf(o)) == name;
}
}  // namespace

bool FindBool(uintptr_t cls, const char* name, Prop& out, uint32_t& mask) {
  return FindProp(cls, name, out) && out.type == "BoolProperty" && out.elem_size == 4 && out.offset >= 0 &&
         objects::IsValid(out.ptr) && core::SafeRead(out.ptr + kPropDetailOffset, mask) &&
         std::has_single_bit(mask);
}

uintptr_t StructOf(const Prop& p) {
  uintptr_t st = 0;
  if (p.type != "StructProperty" || !objects::IsValid(p.ptr) || !core::SafeRead(p.ptr + kPropDetailOffset, st) ||
      !ClassNamed(st, "ScriptStruct"))
    return 0;
  return st;
}

bool FindStructArray(uintptr_t owner, const char* name, StructArray& out) {
  if (!FindProp(owner, name, out.array) || out.array.type != "ArrayProperty" || out.array.elem_size != 12)
    return false;
  uintptr_t inner = 0, elem = 0;
  int32_t size = 0;
  if (!core::SafeRead(out.array.ptr + kPropDetailOffset, inner) || !ClassNamed(inner, "StructProperty")) return false;
  if (!core::SafeRead(inner + kPropDetailOffset, elem) || !ClassNamed(elem, "ScriptStruct")) return false;
  if (L().prop_elem_size < 0 || !core::SafeRead(inner + L().prop_elem_size, size) || size < 8 || size > 512)
    return false;
  out.elem = elem;
  out.elem_size = size;
  return true;
}

}  // namespace it::ue::reflection
