#pragma once
#include <atomic>
#include <string>

namespace it::ui {

// Written once by the init thread (before hooks are installed), read by the render thread.
struct Status {
  std::string exe_hash;
  bool hash_ok = false;
  std::atomic<bool> hash_done{false};
  std::string renderer;  // e.g. "D3D11"
  unsigned backbuffer_w = 0, backbuffer_h = 0;
};
Status& GetStatus();

bool IsVisible();
void Toggle();

// Called between ImGui::NewFrame() and ImGui::Render() on the render thread.
void Draw();

}  // namespace it::ui
