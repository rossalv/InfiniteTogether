#include "ui/overlay.h"

#include <imgui.h>

#include "core/log.h"
#include "core/version.h"

namespace it::ui {
namespace {
Status g_status;
std::atomic<bool> g_visible{false};
bool g_autoscroll = true;

ImVec4 LevelColor(core::log::Level l) {
  switch (l) {
    case core::log::Level::Debug: return {0.6f, 0.6f, 0.6f, 1.f};
    case core::log::Level::Info: return {0.9f, 0.9f, 0.9f, 1.f};
    case core::log::Level::Warn: return {1.f, 0.8f, 0.3f, 1.f};
    case core::log::Level::Error: return {1.f, 0.35f, 0.35f, 1.f};
  }
  return {1, 1, 1, 1};
}

void DrawHashLine() {
  if (!g_status.hash_done) {
    ImGui::TextUnformatted("Exe hash: checking...");
  } else if (g_status.hash_ok) {
    ImGui::TextColored({0.4f, 1.f, 0.4f, 1.f}, "Exe hash OK (%s)", core::kExpectedBuildDesc);
  } else {
    ImGui::TextColored({1.f, 0.35f, 0.35f, 1.f}, "Exe hash MISMATCH: game was patched?");
    ImGui::TextWrapped("Expected %s", core::kExpectedExeSha256);
    ImGui::TextWrapped("Got      %s",
                       g_status.exe_hash.empty() ? "(unreadable)" : g_status.exe_hash.c_str());
  }
}

// Always-on, tiny corner badge (only shown when something needs attention or briefly at start).
void DrawBadge() {
  const bool mismatch = g_status.hash_done && !g_status.hash_ok;
  const bool startup = ImGui::GetTime() < 10.0;
  if (!mismatch && !startup) return;
  ImGui::SetNextWindowPos({10, 10});
  ImGui::SetNextWindowBgAlpha(0.6f);
  ImGui::Begin("##it_badge", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                   ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav);
  if (mismatch)
    ImGui::TextColored({1.f, 0.35f, 0.35f, 1.f}, "InfiniteTogether: exe hash mismatch (F8)");
  else
    ImGui::Text("InfiniteTogether loaded - F8 for overlay");
  ImGui::End();
}

}  // namespace

Status& GetStatus() { return g_status; }
bool IsVisible() { return g_visible; }
void Toggle() {
  g_visible = !g_visible;
  ImGui::GetIO().MouseDrawCursor = g_visible;
}

void Draw() {
  if (!g_visible) {
    DrawBadge();
    return;
  }

  ImGui::SetNextWindowSize({640, 420}, ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowPos({20, 20}, ImGuiCond_FirstUseEver);
  if (ImGui::Begin("InfiniteTogether")) {
    ImGui::Text("Co-op mod loaded - %s %s", core::kModName, core::kModVersion);
    DrawHashLine();
    ImGui::Text("Renderer: %s  %ux%u  |  %.0f FPS", g_status.renderer.c_str(),
                g_status.backbuffer_w, g_status.backbuffer_h, ImGui::GetIO().Framerate);
    ImGui::Separator();

    ImGui::Text("Log (%zu lines)", core::log::Count());
    ImGui::SameLine();
    ImGui::Checkbox("Auto-scroll", &g_autoscroll);
    if (ImGui::BeginChild("##log", {0, 0}, ImGuiChildFlags_Borders,
                          ImGuiWindowFlags_HorizontalScrollbar)) {
      core::log::ForEach([](const core::log::Line& l) {
        ImGui::PushStyleColor(ImGuiCol_Text, LevelColor(l.level));
        ImGui::TextUnformatted(l.text.c_str());
        ImGui::PopStyleColor();
      });
      if (g_autoscroll && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 20)
        ImGui::SetScrollHereY(1.0f);
    }
    ImGui::EndChild();
  }
  ImGui::End();
}

}  // namespace it::ui
