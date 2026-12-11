#pragma once
#include <cstdint>
#include <functional>
#include <string>

// UStruct/UField/UProperty walking, so game fields are found BY NAME (patch-resistant).
namespace it::ue::reflection {

bool Calibrate();  // discovers Layout::field_next/struct_*/prop_* (idempotent)
bool Ready();

uintptr_t SuperOf(uintptr_t ustruct);
uintptr_t ChildrenOf(uintptr_t ustruct);
uintptr_t NextOf(uintptr_t ufield);
bool IsA(uintptr_t cls, uintptr_t base);  // cls == base or derives from it

struct Prop {
  uintptr_t ptr = 0;
  int offset = -1;
  int elem_size = 0;
  std::string name;
  std::string type;  // class name, e.g. "FloatProperty"
};

// Visits properties of `cls` (and its supers when include_super). Return false to stop.
void ForEachProp(uintptr_t cls, bool include_super, const std::function<bool(const Prop&)>& fn);
bool FindProp(uintptr_t cls, const char* name, Prop& out);  // searches the super chain

}  // namespace it::ue::reflection
