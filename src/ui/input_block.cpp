#include "ui/input_block.h"

#include <atomic>
#include <cstring>
#include <mutex>

#include "core/hooks.h"
#include "core/log.h"
#include "ui/overlay.h"

namespace it::ui::input {
namespace {

// dinput.h GUIDs, defined here to avoid linking dxguid.lib.
constexpr GUID kSysMouse = {0x6F1D2B60, 0xD5A0, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
constexpr GUID kSysKeyboard = {0x6F1D2B61, 0xD5A0, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};

// COM vtable slots (dinput.h): IDirectInput8 = IUnknown(3) + CreateDevice(3).
// IDirectInputDevice8: IUnknown(3), GetCapabilities, EnumObjects, GetProperty, SetProperty,
// Acquire, Unacquire, GetDeviceState(9), GetDeviceData(10).
constexpr int kCreateDevice = 3;
constexpr int kGetDeviceState = 9;
constexpr int kGetDeviceData = 10;

using CreateDeviceFn = HRESULT(WINAPI*)(void* self, REFGUID guid, void** out, void* outer);
using GetStateFn = HRESULT(WINAPI*)(void* self, DWORD size, void* data);
using GetDataFn = HRESULT(WINAPI*)(void* self, DWORD obj_size, void* data, DWORD* inout, DWORD flags);

CreateDeviceFn g_create = nullptr;
GetStateFn g_get_state = nullptr;
GetDataFn g_get_data = nullptr;
// The game creates more than one mouse device (seen: two, 2026-12-11), so keep them all.
constexpr int kMaxDevices = 8;
std::atomic<void*> g_devices[kMaxDevices] = {};
std::atomic<bool> g_logged_block{false};

void Track(void* dev) {
  for (auto& slot : g_devices) {
    void* expected = nullptr;
    if (slot.load() == dev || slot.compare_exchange_strong(expected, dev)) return;
  }
  LOG_WARN("Input: more than %d mouse/keyboard devices; %p not blocked", kMaxDevices, dev);
}
std::once_flag g_create_once, g_device_once;
std::atomic<bool> g_logged_state{false}, g_logged_data{false};

void* VtableSlot(void* com, int index) {
  void** vtbl = *static_cast<void***>(com);
  return vtbl[index];
}

bool Blocked(void* dev) {
  if (!dev || !IsVisible()) return false;
  for (const auto& slot : g_devices) {
    if (slot.load() == dev) {
      if (!g_logged_block.exchange(true)) LOG_INFO("Input: blocking game input on %p (overlay open)", dev);
      return true;
    }
  }
  return false;
}

HRESULT WINAPI HkGetDeviceState(void* self, DWORD size, void* data) {
  const HRESULT hr = g_get_state(self, size, data);
  if (!g_logged_state.exchange(true)) LOG_INFO("Input: game reads DirectInput via GetDeviceState");
  if (SUCCEEDED(hr) && data && Blocked(self)) std::memset(data, 0, size);
  return hr;
}

HRESULT WINAPI HkGetDeviceData(void* self, DWORD obj_size, void* data, DWORD* inout, DWORD flags) {
  const HRESULT hr = g_get_data(self, obj_size, data, inout, flags);
  if (!g_logged_data.exchange(true)) LOG_INFO("Input: game reads DirectInput via GetDeviceData");
  if (SUCCEEDED(hr) && inout && Blocked(self)) *inout = 0;  // events read and discarded
  return hr;
}

void HookDevice(void* dev) {
  std::call_once(g_device_once, [dev] {
    // All system devices share dinput8's implementation, so hooking the functions once covers
    // the mouse and the keyboard; Blocked() picks the devices.
    core::hooks::Install(VtableSlot(dev, kGetDeviceState), reinterpret_cast<void*>(&HkGetDeviceState),
                         reinterpret_cast<void**>(&g_get_state), "IDirectInputDevice8::GetDeviceState");
    core::hooks::Install(VtableSlot(dev, kGetDeviceData), reinterpret_cast<void*>(&HkGetDeviceData),
                         reinterpret_cast<void**>(&g_get_data), "IDirectInputDevice8::GetDeviceData");
  });
}

HRESULT WINAPI HkCreateDevice(void* self, REFGUID guid, void** out, void* outer) {
  const HRESULT hr = g_create(self, guid, out, outer);
  if (SUCCEEDED(hr) && out && *out) {
    if (IsEqualGUID(guid, kSysMouse)) {
      LOG_INFO("Input: system mouse device %p", *out);
    } else if (IsEqualGUID(guid, kSysKeyboard)) {
      LOG_INFO("Input: system keyboard device %p", *out);
    } else {
      return hr;  // gamepads etc. are left alone
    }
    Track(*out);
    HookDevice(*out);
  }
  return hr;
}

}  // namespace

void OnDirectInputCreated(void* dinput) {
  if (!dinput) return;
  std::call_once(g_create_once, [dinput] {
    if (!core::hooks::Init()) return;
    if (!core::hooks::Install(VtableSlot(dinput, kCreateDevice), reinterpret_cast<void*>(&HkCreateDevice),
                              reinterpret_cast<void**>(&g_create), "IDirectInput8::CreateDevice"))
      LOG_WARN("Input: overlay cannot block game mouse/keyboard (CreateDevice hook failed)");
  });
}

}  // namespace it::ui::input
