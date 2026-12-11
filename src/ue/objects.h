#pragma once
#include <cstdint>
#include <string>
#include <vector>

// GObjects: the global TArray<UObject*> (UObject::GObjObjects), plus UObject accessors.
namespace it::ue::objects {

bool Find();       // locate GObjects (idempotent)
bool Calibrate();  // discover Layout::obj_* (idempotent; needs names::Ready())
bool Ready();      // Find() and Calibrate() both succeeded

uintptr_t Global();
int Count();
uintptr_t At(int index);
std::vector<uintptr_t> Snapshot();  // copy of the whole pointer array (may contain nulls)

bool IsValid(uintptr_t obj);  // obj is the live entry GObjects[obj->Index]
uintptr_t ClassOf(uintptr_t obj);
uintptr_t OuterOf(uintptr_t obj);
uintptr_t Outermost(uintptr_t obj);
std::string NameOf(uintptr_t obj);  // includes _N number suffix
std::string PathOf(uintptr_t obj);  // Outer.Outer.Name
std::string FullName(uintptr_t obj);  // "ClassName Outer.Name"

// Finds an object by dotted path (e.g. "Engine.Actor"), optionally requiring its class name.
uintptr_t FindByPath(const char* path, const char* class_name = nullptr);

}  // namespace it::ue::objects
