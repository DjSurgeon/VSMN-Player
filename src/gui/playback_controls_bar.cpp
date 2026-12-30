#include "iptv/gui/playback_controls_bar.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace iptv::gui {

ControlCapabilities computeControlCapabilities(PlayerStatus status) noexcept {
  ControlCapabilities caps;
  switch (status) {
    case PlayerStatus::Idle:
    case PlayerStatus::Stopped:
    case PlayerStatus::Error:
      caps.can_play = true;
      break;
    case PlayerStatus::Loading:
      caps.can_stop = true;
      break;
    case PlayerStatus::Playing:
      caps.can_pause = true;
      caps.can_stop = true;
      caps.show_pause_button = true;
      break;
    case PlayerStatus::Paused:
      caps.can_play = true;
      caps.can_stop = true;
      break;
  }
  return caps;
}

float clampVolume(float volume) noexcept {
  if (std::isnan(volume)) {
    return 0.0f;
  }
  return std::clamp(volume, 0.0f, 1.0f);
}

float computeMuteToggleVolume(float current_volume, float& last_unmuted_volume) noexcept {
  const float current = clampVolume(current_volume);
  if (current > 0.0f) {
    last_unmuted_volume = current;
    return 0.0f;
  }
  const float remembered = clampVolume(last_unmuted_volume);
  if (remembered > 0.0f) {
    return remembered;
  }
  last_unmuted_volume = 1.0f;
  return 1.0f;
}

std::string formatQualityLabel(int index, uint32_t height, uint32_t bitrate_kbps) {
  if (index < 0) {
    return "Auto";
  }
  if (height > 0) {
    return std::to_string(height) + "p";
  }
  if (bitrate_kbps > 0) {
    return std::to_string(bitrate_kbps) + " kbps";
  }
  return "Variant " + std::to_string(index);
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
    if (ImGui::Button((current_vol > 0.0f) ? "Mute" : "Unmute")) {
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
    if (state.available_qualities.size() > 1) {
      ImGui::SameLine();
      ImGui::SetNextItemWidth(96.0f);
      std::string preview = "Auto";
      for (const auto& q : state.available_qualities) {
        if (q.index == state.active_quality_index) {
          preview =
              q.label.empty() ? formatQualityLabel(q.index, q.height, q.bitrate_kbps) : q.label;
          break;
        }
      }
      if (ImGui::BeginCombo("##Quality", preview.c_str())) {
        for (const auto& q : state.available_qualities) {
          const std::string lbl =
              q.label.empty() ? formatQualityLabel(q.index, q.height, q.bitrate_kbps) : q.label;
          if (ImGui::Selectable(lbl.c_str(), q.index == state.active_quality_index)) {
            out_commands.selected_quality = q.index;
          }
        }
        ImGui::EndCombo();
      }
    }
    if (state.available_audio_tracks.size() > 1) {
      ImGui::SameLine();
      ImGui::SetNextItemWidth(96.0f);
      std::string preview = "Audio";
      for (const auto& a : state.available_audio_tracks) {
        if (a.index == state.active_audio_track_index) {
          preview = a.label.empty() ? a.language : a.label;
          break;
        }
      }
      if (ImGui::BeginCombo("##AudioTrack", preview.c_str())) {
        for (const auto& a : state.available_audio_tracks) {
          const std::string lbl = a.label.empty() ? a.language : a.label;
          if (ImGui::Selectable(lbl.c_str(), a.index == state.active_audio_track_index)) {
            out_commands.selected_audio_track = a.index;
          }
        }
        ImGui::EndCombo();
      }
    }
    ImGui::SameLine();
    if (ImGui::Button("Channels")) {
      out_commands.toggle_side_panel = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Theme")) {
      out_commands.toggle_theme = true;
    }
  }
  ImGui::End();
}

}  // namespace iptv::gui
