#include "core/crash.h"
#include "ui/d3d11_hook.h"

#include <windows.h>

#include <atomic>
#include <mutex>
#include <d3d11.h>
#include <dxgi.h>

#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#include "core/hooks.h"
#include "core/log.h"
#include "ui/overlay.h"
#include "game/player.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace it::ui::d3d11 {
namespace {

// IDXGISwapChain vtable slots (IUnknown 0-2, IDXGIObject 3-6, IDXGIDeviceSubObject 7).
constexpr int kPresentIndex = 8;
constexpr int kResizeBuffersIndex = 13;

using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
using ResizeBuffersFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT, UINT, DXGI_FORMAT,
                                                    UINT);

PresentFn g_present = nullptr;
ResizeBuffersFn g_resize = nullptr;

// Render-thread state.
IDXGISwapChain* g_swapchain = nullptr;  // the game's swapchain we attached to (not AddRef'd)
ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_context = nullptr;
ID3D11RenderTargetView* g_rtv = nullptr;
HWND g_hwnd = nullptr;
std::atomic<HWND> g_public_hwnd{nullptr};  // published copy of g_hwnd for other threads
WNDPROC g_orig_wndproc = nullptr;
std::atomic<bool> g_ready{false};  // read by the game thread in HkWndProc
bool g_init_failed = false;
// The ImGui context is touched by two threads: the game thread (the window's owner) feeds it
// input in HkWndProc, and the render thread builds the frame in RenderOverlay. ImGui is not
// thread-safe (io.Add*Event push into a vector that NewFrame consumes), so both hold this.
// Input handling stays on the window's thread because the Win32 backend uses per-thread state
// (GetKeyState, SetCapture, TrackMouseEvent). Never wait on the game thread while holding it.
// RECURSIVE on purpose: the backend's ReleaseCapture()/SetCapture() make Windows send
// WM_CAPTURECHANGED straight back into HkWndProc on the same thread while the lock is held.
// A plain std::mutex aborts the process there (verified 2026-12-11: clicking the overlay
// crashed the game with 0xC0000409 in Steam's crashhandler.dll).
std::recursive_mutex g_imgui_mu;
std::atomic<bool> g_f8_pressed{false};

LRESULT CALLBACK HkWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  static ULONGLONG pressed = 0;  // window thread only
  if (msg == WM_KILLFOCUS || IsVisible()) pressed = 0;
  if (!IsVisible() && wp == 'F' && GetForegroundWindow() == hwnd) {
    if (msg == WM_KEYDOWN && !(lp & (1L << 30))) pressed = GetTickCount64();
    if (msg == WM_KEYUP && pressed) {
      if (GetTickCount64() - pressed < 200) game::RequestTap();
      pressed = 0;
    }
  }
  // Queue the edge even if the entire press falls between two Present calls.
  if (msg == WM_KEYDOWN && wp == VK_F8 && !(lp & (1L << 30))) g_f8_pressed = true;
  if (msg == WM_KEYDOWN && wp == VK_ESCAPE && !(lp & (1L << 30)) && GetForegroundWindow() == hwnd) OnEscapeDown();
  if (g_ready && IsVisible()) {
    {
      std::lock_guard<std::recursive_mutex> lock(g_imgui_mu);
      ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp);
    }
    // While the overlay is open, keep mouse/keyboard away from the game where we can.
    // DirectInput reads bypass window messages; ui/input_block.cpp blanks those.
    if ((msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) || (msg >= WM_KEYFIRST && msg <= WM_KEYLAST))
      return 0;
    if (msg == WM_INPUT) return DefWindowProcW(hwnd, msg, wp, lp);
  }
  return CallWindowProcW(g_orig_wndproc, hwnd, msg, wp, lp);
}

void CreateRtv() {
  ID3D11Texture2D* back = nullptr;
  if (FAILED(g_swapchain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back))))
    return;
  D3D11_TEXTURE2D_DESC td{};
  back->GetDesc(&td);
  HRESULT hr = g_device->CreateRenderTargetView(back, nullptr, &g_rtv);
  back->Release();
  GetStatus().backbuffer_w = td.Width;
  GetStatus().backbuffer_h = td.Height;
  if (FAILED(hr))
    LOG_ERROR("CreateRenderTargetView failed 0x%08lx (format %u)", static_cast<unsigned long>(hr),
              static_cast<unsigned>(td.Format));
  else
    LOG_INFO("Backbuffer %ux%u format %u", td.Width, td.Height, static_cast<unsigned>(td.Format));
}

void ReleaseRtv() {
  if (g_rtv) {
    g_rtv->Release();
    g_rtv = nullptr;
  }
}

bool InitImGui(IDXGISwapChain* sc) {
  if (FAILED(sc->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&g_device)))) {
    LOG_ERROR("Present: swapchain has no ID3D11Device (not a D3D11 swapchain?)");
    return false;
  }
  g_device->GetImmediateContext(&g_context);
  DXGI_SWAP_CHAIN_DESC desc{};
  sc->GetDesc(&desc);
  g_hwnd = desc.OutputWindow;
  g_public_hwnd.store(g_hwnd, std::memory_order_release);
  g_swapchain = sc;

  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr;  // never write imgui.ini into the game folder
  io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
  ImGui::StyleColorsDark();
  if (!ImGui_ImplWin32_Init(g_hwnd) || !ImGui_ImplDX11_Init(g_device, g_context)) {
    LOG_ERROR("ImGui backend init failed");
    return false;
  }
  CreateRtv();
  g_orig_wndproc = reinterpret_cast<WNDPROC>(
      SetWindowLongPtrW(g_hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&HkWndProc)));
  LOG_INFO("Overlay initialized on HWND %p (windowed=%d, buffers=%u)", static_cast<void*>(g_hwnd),
           desc.Windowed, desc.BufferCount);
  return true;
}

void RenderOverlay() {
  std::unique_lock<std::recursive_mutex> lock(g_imgui_mu);
  // Edge-detect F8 only while the game window has focus.
  if (g_f8_pressed.exchange(false) && GetForegroundWindow() == g_hwnd) {
    Toggle();
    LOG_INFO("Overlay %s", IsVisible() ? "shown" : "hidden");
  }

  if (!g_rtv) return;

  ImGui_ImplDX11_NewFrame();
  ImGui_ImplWin32_NewFrame();
  ImGui::NewFrame();
  Draw();
  ImGui::Render();
  lock.unlock();  // the draw data is only read below; input events never touch it

  // UE3's RHI caches render-target state: restore what was bound so we don't desync it.
  ID3D11RenderTargetView* old_rtv = nullptr;
  ID3D11DepthStencilView* old_dsv = nullptr;
  g_context->OMGetRenderTargets(1, &old_rtv, &old_dsv);
  g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
  ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());  // backs up/restores the rest of state
  g_context->OMSetRenderTargets(1, &old_rtv, old_dsv);
  if (old_rtv) old_rtv->Release();
  if (old_dsv) old_dsv->Release();
}

HRESULT STDMETHODCALLTYPE HkPresent(IDXGISwapChain* sc, UINT sync, UINT flags) {
  core::crash::render = GetCurrentThreadId();
  if (!g_ready && !g_init_failed) {
    const bool ok = InitImGui(sc);
    g_ready = ok;
    g_init_failed = !ok;
  }
  if (g_ready && sc == g_swapchain) RenderOverlay();
  return g_present(sc, sync, flags);
}

HRESULT STDMETHODCALLTYPE HkResizeBuffers(IDXGISwapChain* sc, UINT count, UINT w, UINT h,
                                          DXGI_FORMAT fmt, UINT flags) {
  const bool ours = g_ready && sc == g_swapchain;
  if (ours) ReleaseRtv();
  HRESULT hr = g_resize(sc, count, w, h, fmt, flags);
  if (ours) {
    CreateRtv();
    LOG_INFO("ResizeBuffers %ux%u -> 0x%08lx", w, h, static_cast<unsigned long>(hr));
  }
  return hr;
}

// Builds a throwaway device + swapchain on a hidden window just to read the vtable.
bool GetSwapchainVtable(void**& vtable_out, IDXGISwapChain*& sc_out, ID3D11Device*& dev_out,
                        ID3D11DeviceContext*& ctx_out, HWND& wnd_out) {
  HMODULE d3d11 = GetModuleHandleW(L"d3d11.dll");
  auto create = reinterpret_cast<PFN_D3D11_CREATE_DEVICE_AND_SWAP_CHAIN>(
      GetProcAddress(d3d11, "D3D11CreateDeviceAndSwapChain"));
  if (!create) return false;

  WNDCLASSEXW wc{sizeof(wc)};
  wc.lpfnWndProc = DefWindowProcW;
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.lpszClassName = L"InfiniteTogetherDummy";
  RegisterClassExW(&wc);
  wnd_out = CreateWindowExW(0, wc.lpszClassName, L"", WS_OVERLAPPEDWINDOW, 0, 0, 64, 64, nullptr,
                            nullptr, wc.hInstance, nullptr);
  if (!wnd_out) return false;

  DXGI_SWAP_CHAIN_DESC sd{};
  sd.BufferCount = 1;
  sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  sd.OutputWindow = wnd_out;
  sd.SampleDesc.Count = 1;
  sd.Windowed = TRUE;
  sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

  D3D_FEATURE_LEVEL fl;
  HRESULT hr = create(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION,
                      &sd, &sc_out, &dev_out, &fl, &ctx_out);
  if (FAILED(hr)) {
    LOG_ERROR("Dummy D3D11 device creation failed 0x%08lx", static_cast<unsigned long>(hr));
    return false;
  }
  vtable_out = *reinterpret_cast<void***>(sc_out);
  return true;
}

}  // namespace

bool Install() {
  // d3d11.dll is delay-loaded by the game: it only appears once the renderer starts.
  constexpr int kWaitMs = 120000;
  int waited = 0;
  while (!GetModuleHandleW(L"d3d11.dll") && waited < kWaitMs) {
    Sleep(100);
    waited += 100;
  }
  if (!GetModuleHandleW(L"d3d11.dll")) {
    LOG_ERROR("d3d11.dll not loaded after %d s: game is probably on the D3D9 path "
              "(unsupported in Phase 1). Overlay disabled.", kWaitMs / 1000);
    GetStatus().renderer = "D3D9?";
    return false;
  }
  LOG_INFO("d3d11.dll loaded after ~%d ms (d3d9.dll %s)", waited,
           GetModuleHandleW(L"d3d9.dll") ? "also loaded" : "not loaded");
  GetStatus().renderer = "D3D11";

  void** vtable = nullptr;
  IDXGISwapChain* sc = nullptr;
  ID3D11Device* dev = nullptr;
  ID3D11DeviceContext* ctx = nullptr;
  HWND wnd = nullptr;
  const bool ok = GetSwapchainVtable(vtable, sc, dev, ctx, wnd);
  void* present = ok ? vtable[kPresentIndex] : nullptr;
  void* resize = ok ? vtable[kResizeBuffersIndex] : nullptr;
  if (sc) sc->Release();
  if (ctx) ctx->Release();
  if (dev) dev->Release();
  if (wnd) DestroyWindow(wnd);
  if (!ok) return false;

  bool hooked = core::hooks::Install(resize, reinterpret_cast<void*>(&HkResizeBuffers),
                                     reinterpret_cast<void**>(&g_resize),
                                     "IDXGISwapChain::ResizeBuffers");
  hooked &= core::hooks::Install(present, reinterpret_cast<void*>(&HkPresent),
                                 reinterpret_cast<void**>(&g_present), "IDXGISwapChain::Present");
  return hooked;
}

HWND GameWindow() { return g_public_hwnd.load(std::memory_order_acquire); }

}  // namespace it::ui::d3d11
