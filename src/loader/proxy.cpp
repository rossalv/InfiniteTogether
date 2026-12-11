// dinput8.dll proxy.
//
// BioShockInfinite.exe statically imports DINPUT8.dll!DirectInput8Create. Windows looks
// for it in the exe folder first (dinput8 is not a KnownDLL), so our DLL loads at process
// start. Every export forwards to the real DLL:
//   1. <our folder>\dinput8_chain.dll if present (another mod, e.g. ReShade/ASI loader), else
//   2. the system dinput8.dll (SysWOW64 for this 32-bit process).
#include <windows.h>
#include <unknwn.h>

#include <mutex>
#include <string>

#include "core/log.h"
#include "core/paths.h"
#include "ui/input_block.h"

// Explicit x86 stdcall-decorated exports (unambiguous, no .def needed).
#pragma comment(linker, "/EXPORT:DirectInput8Create=_Proxy_DirectInput8Create@20")
#pragma comment(linker, "/EXPORT:DllCanUnloadNow=_Proxy_DllCanUnloadNow@0,PRIVATE")
#pragma comment(linker, "/EXPORT:DllGetClassObject=_Proxy_DllGetClassObject@12,PRIVATE")
#pragma comment(linker, "/EXPORT:DllRegisterServer=_Proxy_DllRegisterServer@0,PRIVATE")
#pragma comment(linker, "/EXPORT:DllUnregisterServer=_Proxy_DllUnregisterServer@0,PRIVATE")
#pragma comment(linker, "/EXPORT:GetdfDIJoystick=_Proxy_GetdfDIJoystick@0")

namespace {

std::once_flag g_once;
HMODULE g_real = nullptr;

void LoadReal() {
  std::call_once(g_once, [] {
    std::wstring chain = it::core::paths::SelfDir() + L"\\dinput8_chain.dll";
    if (GetFileAttributesW(chain.c_str()) != INVALID_FILE_ATTRIBUTES) {
      g_real = LoadLibraryW(chain.c_str());
      LOG_INFO("dinput8 proxy: chain-loading %s -> %p", it::core::paths::Narrow(chain).c_str(),
               static_cast<void*>(g_real));
      if (g_real) return;
    }
    wchar_t sys[MAX_PATH];
    UINT n = GetSystemDirectoryW(sys, MAX_PATH);  // WOW64 redirects System32 -> SysWOW64
    std::wstring path = std::wstring(sys, n) + L"\\dinput8.dll";
    g_real = LoadLibraryW(path.c_str());
    if (g_real)
      LOG_INFO("dinput8 proxy: forwarding to system dinput8.dll (%p)", static_cast<void*>(g_real));
    else
      LOG_ERROR("dinput8 proxy: failed to load %s (err %lu)", it::core::paths::Narrow(path).c_str(),
                GetLastError());
  });
}

template <typename Fn>
Fn Real(const char* name) {
  LoadReal();
  return g_real ? reinterpret_cast<Fn>(GetProcAddress(g_real, name)) : nullptr;
}

}  // namespace

extern "C" {

HRESULT WINAPI Proxy_DirectInput8Create(HINSTANCE inst, DWORD version, REFIID riid, LPVOID* out,
                                        LPUNKNOWN outer) {
  using Fn = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);
  static Fn fn = Real<Fn>("DirectInput8Create");
  if (!fn) return E_FAIL;
  HRESULT hr = fn(inst, version, riid, out, outer);
  LOG_INFO("DirectInput8Create(version=0x%lx) -> 0x%08lx", version, static_cast<unsigned long>(hr));
  if (SUCCEEDED(hr) && out && *out && !outer) it::ui::input::OnDirectInputCreated(*out);
  return hr;
}

HRESULT WINAPI Proxy_DllCanUnloadNow() { return S_FALSE; }  // we stay loaded for the process

HRESULT WINAPI Proxy_DllGetClassObject(REFCLSID clsid, REFIID riid, LPVOID* out) {
  using Fn = HRESULT(WINAPI*)(REFCLSID, REFIID, LPVOID*);
  static Fn fn = Real<Fn>("DllGetClassObject");
  return fn ? fn(clsid, riid, out) : CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI Proxy_DllRegisterServer() {
  using Fn = HRESULT(WINAPI*)();
  static Fn fn = Real<Fn>("DllRegisterServer");
  return fn ? fn() : E_FAIL;
}

HRESULT WINAPI Proxy_DllUnregisterServer() {
  using Fn = HRESULT(WINAPI*)();
  static Fn fn = Real<Fn>("DllUnregisterServer");
  return fn ? fn() : E_FAIL;
}

const void* WINAPI Proxy_GetdfDIJoystick() {
  using Fn = const void*(WINAPI*)();
  static Fn fn = Real<Fn>("GetdfDIJoystick");
  return fn ? fn() : nullptr;
}

}  // extern "C"
