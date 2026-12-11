#pragma once

namespace it::ui::d3d11 {

// Blocks (on the init thread) until the game has loaded d3d11.dll, then hooks
// IDXGISwapChain::Present and ResizeBuffers via a throwaway device/swapchain's vtable.
bool Install();

}  // namespace it::ui::d3d11
