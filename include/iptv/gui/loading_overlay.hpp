#pragma once

#include "iptv/gui/gui_layout.hpp"
#include "iptv/gui/player_state.hpp"
#include "iptv/gui/ui_commands.hpp"

namespace iptv::gui {

/** @brief Visual mode of the non-blocking loading/reconnect overlay. */
enum class LoadingOverlayMode { Hidden, Buffering, Reconnect };

/** @brief Per-frame state for the buffering spinner animation and stall detector. */
struct LoadingOverlayState {
  float spinner_phase_rad{0.0f};    ///< Current spinner rotation angle in radians.
  float stall_sec{0.0f};            ///< Seconds elapsed in Playing with fps <= 0.
  float stall_threshold_sec{4.0f};  ///< Seconds before showing Reconnect on stall.
};

/**
 * @brief Updates spinner animation and stall timer and computes the active overlay mode.
 * @param overlay Mutable overlay state.
 * @param player Current player telemetry snapshot.
 * @param playlist_loading True while a channel list fetch/parse is in progress.
 * @param delta_sec Frame delta time in seconds (non-positive or NaN ignored).
 * @return Active LoadingOverlayMode to render.
 */
[[nodiscard]] LoadingOverlayMode updateLoadingOverlay(LoadingOverlayState& overlay,
                                                      const PlayerState& player,
                                                      bool playlist_loading,
                                                      float delta_sec) noexcept;

/**
 * @brief Renders a centered non-blocking buffering spinner or Reconnect button over video_bounds.
 * @param mode Computed LoadingOverlayMode.
 * @param overlay Overlay state containing spinner_phase_rad.
 * @param video_bounds Video viewport bounds computed by computeMainLayout().
 * @param out_commands Output commands populated when Reconnect is clicked.
 */
void renderLoadingOverlay(LoadingOverlayMode mode, const LoadingOverlayState& overlay,
                          const LayoutRect& video_bounds, UiCommands& out_commands);

}  // namespace iptv::gui
