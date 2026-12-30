#include "iptv/gui/osd_overlay.hpp"

#include <imgui.h>

#include <algorithm>
#include <utility>

namespace iptv::gui {

std::string_view themeToString(UiTheme theme) noexcept {
  return theme == UiTheme::Light ? "light" : "dark";
}

UiTheme themeFromString(std::string_view str) noexcept {
  return str == "light" ? UiTheme::Light : UiTheme::Dark;
}

UiTheme toggleTheme(UiTheme theme) noexcept {
  return theme == UiTheme::Dark ? UiTheme::Light : UiTheme::Dark;
}

void triggerOsd(OsdOverlayState& state, std::string text, float duration_sec) {
  state.text = std::move(text);
  const float d = (duration_sec > 0.0f) ? duration_sec : 1.5f;
  state.total_sec = d;
  state.remaining_sec = d;
}

void tickOsd(OsdOverlayState& state, float delta_sec) noexcept {
  if (delta_sec <= 0.0f || state.remaining_sec <= 0.0f) {
    return;
  }
  state.remaining_sec = std::max(0.0f, state.remaining_sec - delta_sec);
}

float osdAlpha(const OsdOverlayState& state) noexcept {
  if (state.remaining_sec <= 0.0f || state.text.empty()) {
    return 0.0f;
  }
  constexpr float kFadeSec = 0.3f;
  if (state.remaining_sec >= kFadeSec) {
    return 1.0f;
  }
  return std::clamp(state.remaining_sec / kFadeSec, 0.0f, 1.0f);
}

void applyImGuiTheme(UiTheme theme) {
  if (theme == UiTheme::Light) {
    ImGui::StyleColorsLight();
  } else {
    ImGui::StyleColorsDark();
  }
}

void renderOsdOverlay(const OsdOverlayState& state, const LayoutRect& viewport) {
  const float alpha = osdAlpha(state);
  if (alpha <= 0.0f || viewport.width <= 0.0f || viewport.height <= 0.0f) {
    return;
  }
  ImGui::SetNextWindowPos(ImVec2(viewport.x + viewport.width - 16.0f, viewport.y + 16.0f),
                          ImGuiCond_Always, ImVec2(1.0f, 0.0f));
  ImGui::SetNextWindowBgAlpha(0.75f * alpha);
  ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
  constexpr ImGuiWindowFlags kFlags =
      ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
      ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
      ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs;
  if (ImGui::Begin("##OsdOverlay", nullptr, kFlags)) {
    ImGui::TextUnformatted(state.text.c_str());
  }
  ImGui::End();
  ImGui::PopStyleVar();
}

}  // namespace iptv::gui
