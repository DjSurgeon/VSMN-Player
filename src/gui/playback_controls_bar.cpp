#include "iptv/gui/playback_controls_bar.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace iptv::gui {

ControlCapabilities computeControlCapabilities(PlayerStatus status) noexcept {
  switch (status) {
    case PlayerStatus::Idle:
    case PlayerStatus::Stopped:
    case PlayerStatus::Error:
      return {true, false, false, false};
    case PlayerStatus::Loading:
      return {false, false, true, false};
    case PlayerStatus::Playing:
      return {false, true, true, true};
    case PlayerStatus::Paused:
      return {true, false, true, false};
  }
  return {false, false, false, false};
}

float clampVolume(float volume) noexcept {
  if (std::isnan(volume)) {
    return 0.0f;
  }
  if (volume < 0.0f) {
    return 0.0f;
  }
  if (volume > 1.0f) {
    return 1.0f;
  }
  return volume;
}

float computeMuteToggleVolume(float current_volume, float& last_unmuted_volume) noexcept {
  const float clamped = clampVolume(current_volume);
  if (clamped > 0.0f) {
    last_unmuted_volume = clamped;
    return 0.0f;
  }
  const float restored = clampVolume(last_unmuted_volume);
  if (restored > 0.0f) {
    return restored;
  }
  last_unmuted_volume = 1.0f;
  return 1.0f;
}

void renderPlaybackControlsBar(const PlayerState& state, const LayoutRect& bounds,
                               UiCommands& out_commands, float& last_unmuted_volume) {
  if (bounds.width <= 0.0f || bounds.height <= 0.0f) {
    return;
  }
  ImGui::SetNextWindowPos(ImVec2(bounds.x, bounds.y), ImGuiCond_Always);
  ImGui::SetNextWindowSize(ImVec2(bounds.width, bounds.height), ImGuiCond_Always);
  constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                      ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                      ImGuiWindowFlags_NoScrollbar;
  if (ImGui::Begin("##PlaybackControlsBar", nullptr, kFlags)) {
    const auto caps = computeControlCapabilities(state.status);
    ImGui::BeginDisabled(!caps.can_play && !caps.can_pause);
    if (ImGui::Button(caps.show_pause_button ? "Pause" : "Play")) {
      if (caps.show_pause_button) {
        out_commands.pause = true;
      } else {
        out_commands.play = true;
      }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!caps.can_stop);
    if (ImGui::Button("Stop")) {
      out_commands.stop = true;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    const float current_vol = clampVolume(state.volume);
    const char* mute_label = (current_vol > 0.0f) ? "Mute" : "Unmute";
    if (ImGui::Button(mute_label)) {
      out_commands.volume = computeMuteToggleVolume(current_vol, last_unmuted_volume);
    }
    ImGui::SameLine();
    float volume_pct = current_vol * 100.0f;
    ImGui::SetNextItemWidth(140.0f);
    if (ImGui::SliderFloat("##Volume", &volume_pct, 0.0f, 100.0f, "%.0f%%")) {
      const float next_vol = clampVolume(volume_pct / 100.0f);
      if (next_vol > 0.0f) {
        last_unmuted_volume = next_vol;
      }
      out_commands.volume = next_vol;
    }
    ImGui::SameLine();
    if (ImGui::Button("Channels")) {
      out_commands.toggle_side_panel = true;
    }
  }
  ImGui::End();
}

}  // namespace iptv::gui
