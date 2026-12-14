#include "core/crash.h"
#include <windows.h>

#include "core/hooks.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/sha256.h"
#include "core/version.h"
#include "game/player.h"
#include "net/net.h"
#include "ui/d3d11_hook.h"
#include "ui/overlay.h"

namespace {

using namespace it;

void NetLog(int level, const char* msg) {
  if (level >= 2) LOG_ERROR("[net] %s", msg);
  else if (level == 1) LOG_WARN("[net] %s", msg);
  else LOG_INFO("[net] %s", msg);
}

DWORD WINAPI InitThread(LPVOID) {
  core::crash::init = GetCurrentThreadId();
  core::log::Init(core::paths::SelfDir() + L"\\InfiniteTogether.log");
  LOG_INFO("%s %s starting", core::kModName, core::kModVersion);

  const std::wstring exe = core::paths::HostExePath();
  LOG_INFO("Host exe: %s", core::paths::Narrow(exe).c_str());
  LOG_INFO("Exe base %p, our module %p", static_cast<void*>(GetModuleHandleW(nullptr)),
           static_cast<void*>(core::paths::Self()));

  // --- Exe hash check (Status is written here, before any hook can read it) ---
  ui::Status& st = ui::GetStatus();
  st.exe_hash = core::Sha256File(exe);
  st.hash_ok = (st.exe_hash == core::kExpectedExeSha256);
  if (st.exe_hash.empty())
    LOG_ERROR("Exe hash: could not read %s", core::paths::Narrow(exe).c_str());
  else if (st.hash_ok)
    LOG_INFO("Exe hash OK (%s): %s", core::kExpectedBuildDesc, st.exe_hash.c_str());
  else
    LOG_WARN("Exe hash MISMATCH. Expected %s, got %s. The game was probably patched; "
             "signatures may fail.", core::kExpectedExeSha256, st.exe_hash.c_str());
  st.hash_done = true;

  // Network thread (idle until Host/Join from the overlay). The peer must run the same exe.
  net::SetLogger(&NetLog);
  if (!net::Start({core::kModVersion, st.exe_hash})) LOG_ERROR("Net: failed to start");
  {
    // 0.11.0: how long a joiner tries again by itself after its link dropped ([Net]
    // AutoReconnect, seconds; 0 = never, Rejoin in the lobby panel still works).
    const UINT secs = GetPrivateProfileIntW(L"Net", L"AutoReconnect", 60,
                                            (core::paths::SelfDir() + L"\\InfiniteTogether.ini").c_str());
    net::SetAutoReconnect(secs > 600 ? 60 : secs);  // "-1" reads as a huge number: taken as a typo
    LOG_INFO("Net: a dropped link is tried again for %u s", net::AutoReconnect());
  }

  game::StartSampler();  // finds GNames/GObjects and samples the player (read-only)

  if (!core::hooks::Init()) return 1;
  ui::d3d11::Install();  // waits for the game to load d3d11.dll
  return 0;
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved) {
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(module);
    it::core::paths::SetModule(module);

    // Only activate inside the game; anywhere else we are a plain dinput8 forwarder.
    if (_wcsicmp(it::core::paths::HostExeName().c_str(), L"BioShockInfinite.exe") != 0)
      return TRUE;

    // Pin ourselves: hooks point into this module, so it must never unload.
    HMODULE pinned;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                       reinterpret_cast<LPCWSTR>(&DllMain), &pinned);

    // No heavy work under the loader lock.
    if (HANDLE t = CreateThread(nullptr, 0, InitThread, nullptr, 0, nullptr)) CloseHandle(t);
  } else if (reason == DLL_PROCESS_DETACH && reserved == nullptr) {
    it::core::hooks::Shutdown();
  }
  return TRUE;
}
