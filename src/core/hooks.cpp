#include "core/hooks.h"

#include <MinHook.h>

#include "core/log.h"

namespace it::core::hooks {

bool Init() {
  MH_STATUS s = MH_Initialize();
  if (s != MH_OK && s != MH_ERROR_ALREADY_INITIALIZED) {
    LOG_ERROR("MinHook init failed: %s", MH_StatusToString(s));
    return false;
  }
  LOG_INFO("MinHook initialized");
  return true;
}

bool Install(void* target, void* detour, void** original, const char* name) {
  MH_STATUS s = MH_CreateHook(target, detour, original);
  if (s != MH_OK) {
    LOG_ERROR("Hook %s @%p: create failed: %s", name, target, MH_StatusToString(s));
    return false;
  }
  s = MH_EnableHook(target);
  if (s != MH_OK) {
    LOG_ERROR("Hook %s @%p: enable failed: %s", name, target, MH_StatusToString(s));
    MH_RemoveHook(target);
    return false;
  }
  LOG_INFO("Hook %s installed @%p", name, target);
  return true;
}

void Shutdown() {
  MH_DisableHook(MH_ALL_HOOKS);
  MH_Uninitialize();
}

}  // namespace it::core::hooks
