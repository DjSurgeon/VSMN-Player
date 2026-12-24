#pragma once

#include "iptv/gui/gui_layout.hpp"
#include "iptv/gui/player_state.hpp"
#include "iptv/gui/ui_commands.hpp"

namespace iptv::gui {

/**
 * @brief Describes the playback control capabilities for a player state.
 */
struct ControlCapabilities {
  /**
   * @brief Whether the play action is available.
   */
  bool can_play{false};
  /**
   * @brief Whether the pause action is available.
   */
  bool can_pause{false};
  /**
   * @brief Whether the stop action is available.
   */
  bool can_stop{false};
  /**
   * @brief Whether the pause button should be shown instead of the play button.
   */
  bool show_pause_button{false};
};

/**
 * @brief Computes the control capabilities for the given player status.
 * @param status The current player status.
 * @return The computed control capabilities.
 */
[[nodiscard]] ControlCapabilities computeControlCapabilities(PlayerStatus status) noexcept;

/**
 * @brief Clamps a volume value to the valid range [0.0f, 1.0f].
 * @param volume The volume to clamp.
 * @return The clamped volume.
 */
[[nodiscard]] float clampVolume(float volume) noexcept;

/**
 * @brief Computes the volume to apply for a mute toggle.
 * @param current_volume The current volume.
 * @param last_unmuted_volume Reference to the last unmuted volume.
 * @return The volume to set for the toggle.
 */
[[nodiscard]] float computeMuteToggleVolume(float current_volume,
                                            float& last_unmuted_volume) noexcept;

/**
 * @brief Renders the playback controls bar for the given state and bounds.
 * @param state The player state.
 * @param bounds The layout bounds of the bar.
 * @param out_commands The output commands to fill.
 * @param last_unmuted_volume Reference to the last unmuted volume.
 */
void renderPlaybackControlsBar(const PlayerState& state, const LayoutRect& bounds,
                               UiCommands& out_commands, float& last_unmuted_volume);

}  // namespace iptv::gui
