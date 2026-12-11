#pragma once
#include <windows.h>

namespace it::ui::d3d11 {

// Blocks (on the init thread) until the game has loaded d3d11.dll, then hooks
// IDXGISwapChain::Present and ResizeBuffers via a throwaway device/swapchain's vtable.
bool Install();

// The game's window (the swapchain's OutputWindow), or null before the first Present.
// Its owning thread is the UE3 game thread. Safe to call from any thread.
HWND GameWindow();

}  // namespace it::ui::d3d11
