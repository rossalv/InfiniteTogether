#pragma once
#include <cstdint>

#include "core/safe_read.h"
#include "ue/layout.h"
#include "ue/objects.h"

// The identity of a game object we keep a pointer to across frames: pointer + GObjects index +
// FName + class, all re-checked before each use. A destroyed object's address can be reused by a
// new one (PLAN.md Q8), so the pointer alone proves nothing. Guarded reads only: any thread.
namespace it::game::ident {

struct Ref {
  uintptr_t ptr{}, cls{};
  int32_t index{-1}, name{}, number{};
};

// The identity of live object `o` now ({} if it is not a live object).
inline Ref Capture(uintptr_t o) {
  Ref a;
  const auto& l = ue::L();
  if (!ue::objects::IsValid(o) || !core::SafeRead(o + static_cast<uintptr_t>(l.obj_index), a.index) ||
      !core::SafeRead(o + static_cast<uintptr_t>(l.obj_name), a.name) ||
      !core::SafeRead(o + static_cast<uintptr_t>(l.obj_name) + 4, a.number))
    return {};
  a.ptr = o;
  a.cls = ue::objects::ClassOf(o);
  return a;
}

// The same object identity (both captured by Capture; no memory read).
inline bool SameRef(const Ref& a, const Ref& b) {
  return a.ptr == b.ptr && a.cls == b.cls && a.index == b.index && a.name == b.name && a.number == b.number;
}

// Is `a` still that live object? (An actor being destroyed can still pass: callers that care
// also check Actor.bDeleteMe, see combat.cpp Same.)
inline bool Live(const Ref& a) {
  if (!a.ptr || !ue::objects::IsValid(a.ptr) || ue::objects::ClassOf(a.ptr) != a.cls) return false;
  const auto& l = ue::L();
  int32_t index = -1, name = 0, number = 0;
  return core::SafeRead(a.ptr + static_cast<uintptr_t>(l.obj_index), index) &&
         core::SafeRead(a.ptr + static_cast<uintptr_t>(l.obj_name), name) &&
         core::SafeRead(a.ptr + static_cast<uintptr_t>(l.obj_name) + 4, number) && index == a.index &&
         name == a.name && number == a.number;
}

}  // namespace it::game::ident
