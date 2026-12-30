#include "iptv/gui/loading_overlay.hpp"

#include <imgui.h>

#include <cmath>

namespace iptv::gui {

namespace {
constexpr float kTwoPi = 6.2831853f;
constexpr float kSpinSpeedRadPerSec = 5.0f;

void advanceSpinner(LoadingOverlayState& overlay, float delta_sec) noexcept {
  if (!std::isfinite(delta_sec) || delta_sec <= 0.0f) {
    return;
  }
  overlay.spinner_phase_rad =
      std::fmod(overlay.spinner_phase_rad + delta_sec * kSpinSpeedRadPerSec, kTwoPi);
}
}  // namespace

LoadingOverlayMode updateLoadingOverlay(LoadingOverlayState& overlay, const PlayerState& player,
                                        bool playlist_loading, float delta_sec) noexcept {
  const bool valid_dt = std::isfinite(delta_sec) && delta_sec > 0.0f;
  if (playlist_loading || player.status == PlayerStatus::Loading) {
    overlay.stall_sec = 0.0f;
    advanceSpinner(overlay, delta_sec);
    return LoadingOverlayMode::Buffering;
  }
  if (player.status == PlayerStatus::Error) {
    overlay.stall_sec = 0.0f;
    return LoadingOverlayMode::Reconnect;
  }
  if (player.status == PlayerStatus::Playing) {
    if (player.fps <= 0.0f) {
      if (valid_dt) {
        overlay.stall_sec += delta_sec;
      }
      if (overlay.stall_sec >= overlay.stall_threshold_sec) {
        return LoadingOverlayMode::Reconnect;
      }
      if (overlay.stall_sec >= 0.5f) {
        advanceSpinner(overlay, delta_sec);
        return LoadingOverlayMode::Buffering;
      }
      return LoadingOverlayMode::Hidden;
    }
    overlay.stall_sec = 0.0f;
    return LoadingOverlayMode::Hidden;
  }
  overlay.stall_sec = 0.0f;
  return LoadingOverlayMode::Hidden;
}

void renderLoadingOverlay(LoadingOverlayMode mode, const LoadingOverlayState& overlay,
                          const LayoutRect& video_bounds, UiCommands& out_commands) {
  if (mode == LoadingOverlayMode::Hidden || video_bounds.width <= 0.0f ||
      video_bounds.height <= 0.0f) {
    return;
  }
  const ImVec2 center(video_bounds.x + video_bounds.width * 0.5f,
                      video_bounds.y + video_bounds.height * 0.5f);
  ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
  ImGui::SetNextWindowBgAlpha(0.75f);
  constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                      ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                      ImGuiWindowFlags_NoFocusOnAppearing |
                                      ImGuiWindowFlags_AlwaysAutoResize;
  if (ImGui::Begin("##LoadingReconnectOverlay", nullptr, kFlags)) {
    if (mode == LoadingOverlayMode::Buffering) {
      const ImVec2 pos = ImGui::GetCursorScreenPos();
      const float r = 12.0f;
      ImDrawList* dl = ImGui::GetWindowDrawList();
      dl->PathArcTo(ImVec2(pos.x + r, pos.y + r), r, overlay.spinner_phase_rad,
                    overlay.spinner_phase_rad + 4.2f, 20);
      dl->PathStroke(IM_COL32(230, 230, 255, 255), false, 3.0f);
      ImGui::Dummy(ImVec2(r * 2.0f, r * 2.0f));
      ImGui::SameLine();
      ImGui::TextUnformatted("Buffering...");
    } else {
      ImGui::TextUnformatted("Stream unavailable");
      if (ImGui::Button("Reconnect")) {
        out_commands.reconnect = true;
      }
    }
  }
  ImGui::End();
}

}  // namespace iptv::gui
