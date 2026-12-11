#pragma once
#include <string>

namespace it::ue {

// Incremental, idempotent: finds GNames, GObjects, then calibrates layouts. Call
// repeatedly (e.g. every few seconds) until it returns true. Logs each milestone once.
bool Init();
bool Ready();
std::string Status();  // short human-readable state for the overlay

// Dumps (call from the sampler thread). Return number of entries written, -1 on error.
int DumpNames(const std::wstring& path);
int DumpObjects(const std::wstring& path);
int DumpClasses(const std::wstring& path);

}  // namespace it::ue
