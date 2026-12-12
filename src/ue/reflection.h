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

// ---- typed properties ---------------------------------------------------------------------------
// A typed property keeps its type's detail right after the UProperty part, all in the same
// slot: UBoolProperty::BitMask, UObjectProperty::PropertyClass, UStructProperty::Struct,
// UArrayProperty::Inner (docs/offsets.md; the bit mask, Struct and Inner are verified in game).
// Every pointer read from it is checked to be a live object of the expected class before use.
inline constexpr uintptr_t kPropDetailOffset = 0x58;

// A bool field by name (searches the super chain): its property and its one-bit mask in the
// 4-byte word at Prop::offset. False if it is missing or not a bool.
bool FindBool(uintptr_t cls, const char* name, Prop& out, uint32_t& mask);

// The UScriptStruct of a StructProperty; 0 if `p` is not one, or the pointer is not a live
// ScriptStruct. Its fields are found with FindProp(struct, ...), offsets relative to the struct.
uintptr_t StructOf(const Prop& p);

// An array-of-structs field (TArray<SomeStruct>): the array property, the element's
// UScriptStruct and the element's size in bytes.
struct StructArray {
  Prop array;
  uintptr_t elem = 0;
  int elem_size = 0;
};
bool FindStructArray(uintptr_t owner, const char* name, StructArray& out);

}  // namespace it::ue::reflection
