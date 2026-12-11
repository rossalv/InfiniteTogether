#pragma once

namespace it::core::hooks {

bool Init();
// Creates and enables a hook. `name` is for the log only.
bool Install(void* target, void* detour, void** original, const char* name);
void Shutdown();

}  // namespace it::core::hooks
