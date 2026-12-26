#include "iptv/gui/error_notification.hpp"

#include <imgui.h>

#include <cmath>

namespace iptv::gui {

void syncErrorNotification(const PlayerState& player, ErrorNotificationState& notif) {
  if (!player.last_error.has_value() || player.last_error->empty()) {
    notif.visible = false;
    notif.active_message.clear();
    notif.last_seen_error.clear();
    notif.remaining_sec = 0.0f;
    return;
  }
  if (*player.last_error != notif.last_seen_error) {
    notif.visible = true;
    notif.active_message = *player.last_error;
    notif.last_seen_error = *player.last_error;
    notif.remaining_sec = (notif.auto_dismiss_sec > 0.0f) ? notif.auto_dismiss_sec : 0.0f;
  }
}

void tickErrorNotification(ErrorNotificationState& notif, float delta_sec) noexcept {
  if (!notif.visible || std::isnan(delta_sec) || delta_sec <= 0.0f) {
    return;
  }
  notif.remaining_sec -= delta_sec;
  if (notif.remaining_sec <= 0.0f) {
    notif.remaining_sec = 0.0f;
    notif.visible = false;
  }
}

void dismissErrorNotification(ErrorNotificationState& notif) noexcept {
  notif.visible = false;
  notif.remaining_sec = 0.0f;
}

void renderErrorNotification(ErrorNotificationState& notif, const LayoutRect& video_bounds) {
  if (!notif.visible || notif.active_message.empty() || video_bounds.width <= 0.0f ||
      video_bounds.height <= 0.0f) {
    return;
  }
  constexpr float kMargin = 12.0f;
  ImGui::SetNextWindowPos(
      ImVec2(video_bounds.x + video_bounds.width - kMargin, video_bounds.y + kMargin),
      ImGuiCond_Always, ImVec2(1.0f, 0.0f));
  ImGui::SetNextWindowBgAlpha(0.88f);
  constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                      ImGuiWindowFlags_NoSavedSettings |
                                      ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav |
                                      ImGuiWindowFlags_AlwaysAutoResize;
  if (ImGui::Begin("##ErrorNotification", nullptr, kFlags)) {
    ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "Error");
    ImGui::SameLine();
    if (ImGui::SmallButton("X")) {
      dismissErrorNotification(notif);
    }
    ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + 320.0f);
    ImGui::TextUnformatted(notif.active_message.c_str());
    ImGui::PopTextWrapPos();
  }
  ImGui::End();
}

}  // namespace iptv::gui
