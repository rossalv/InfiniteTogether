#pragma once
#include <cstdint>
#include <string>

// GNames: the global TArray<FNameEntry*> (FName::Names).
namespace it::ue::names {

// Locates GNames. Idempotent. Logs which method succeeded.
bool Find();
bool TryAt(uintptr_t global, const char* method);  // validate+adopt a candidate global
bool Ready();
uintptr_t Global();  // address of the TArray global inside the exe's .data
int Count();
std::string Get(int index);  // "" if out of range / unreadable
int IndexOf(const char* name);  // -1 if absent. Scans every name: not for per-frame use.

}  // namespace it::ue::names
