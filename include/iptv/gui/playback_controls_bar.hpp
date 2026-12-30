#pragma once

#include <cstdint>
#include <string>

#include "iptv/gui/gui_layout.hpp"
#include "iptv/gui/player_state.hpp"
#include "iptv/gui/ui_commands.hpp"

namespace iptv::gui {

/** @brief Describes the playback control capabilities for a player state. */
struct ControlCapabilities {
  bool can_play{false};           ///< Whether the play action is available.
  bool can_pause{false};          ///< Whether the pause action is available.
  bool can_stop{false};           ///< Whether the stop action is available.
  bool show_pause_button{false};  ///< Whether Pause should be shown instead of Play.
};

/** @brief Computes the control capabilities for the given player status. */
[[nodiscard]] ControlCapabilities computeControlCapabilities(PlayerStatus status) noexcept;

/** @brief Clamps a volume value to the valid range [0.0f, 1.0f]. */
[[nodiscard]] float clampVolume(float volume) noexcept;

/** @brief Computes the volume to apply for a mute toggle. */
[[nodiscard]] float computeMuteToggleVolume(float current_volume,
                                            float& last_unmuted_volume) noexcept;

/**
 * @brief Formats a compact human-readable label for an HLS quality variant.
 * @param index Variant index (-1 for automatic ABR).
 * @param height Video height in pixels (0 if unknown).
 * @param bitrate_kbps Variant bitrate in kbps.
 * @return Label string (e.g., "Auto", "1080p", "2500 kbps").
 */
[[nodiscard]] std::string formatQualityLabel(int index, uint32_t height, uint32_t bitrate_kbps);

/** @brief Renders the playback controls bar for the given state and bounds. */
void renderPlaybackControlsBar(const PlayerState& state, const LayoutRect& bounds,
                               UiCommands& out_commands, float& last_unmuted_volume);

}  // namespace iptv::gui
