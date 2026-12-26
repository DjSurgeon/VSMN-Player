#pragma once

#include <string>

#include "iptv/gui/gui_layout.hpp"
#include "iptv/gui/player_state.hpp"

namespace iptv::gui {

/** @brief State for the error notification overlay. */
struct ErrorNotificationState {
  bool visible{false};
  std::string active_message;
  std::string last_seen_error;
  float remaining_sec{0.0f};
  float auto_dismiss_sec{5.0f};
};

/** @brief Sync the notification state from the player state. */
void syncErrorNotification(const PlayerState& player, ErrorNotificationState& notif);

/** @brief Advance the notification's remaining time. */
void tickErrorNotification(ErrorNotificationState& notif, float delta_sec) noexcept;

/** @brief Dismiss the notification immediately. */
void dismissErrorNotification(ErrorNotificationState& notif) noexcept;

/** @brief Render the notification as an overlay window. */
void renderErrorNotification(ErrorNotificationState& notif, const LayoutRect& video_bounds);

}  // namespace iptv::gui
