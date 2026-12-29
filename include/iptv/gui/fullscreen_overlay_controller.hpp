#pragma once

namespace iptv::gui {

/** @brief State machine for fullscreen mode and automatic controls-bar hiding. */
struct FullscreenOverlayState {
  bool fullscreen{false};            ///< True when the window is in fullscreen mode.
  bool controls_visible{true};       ///< True when bottom playback controls should be rendered.
  bool saved_side_panel_open{true};  ///< Side panel state saved before entering fullscreen.
  float idle_sec{0.0f};              ///< Seconds elapsed since last pointer movement in fullscreen.
  float auto_hide_sec{3.0f};         ///< Inactivity timeout in seconds before hiding controls.
};

/**
 * @brief Sets fullscreen state, hiding/restoring the side panel cleanly.
 * @param state Fullscreen overlay state to update.
 * @param enabled Target fullscreen state.
 * @param side_panel_open Current side-panel open flag (saved on enter, restored on exit).
 * @return True if fullscreen state actually changed.
 */
bool setFullscreenState(FullscreenOverlayState& state, bool enabled,
                        bool& side_panel_open) noexcept;

/**
 * @brief Toggles fullscreen state, hiding/restoring the side panel cleanly.
 * @param state Fullscreen overlay state to update.
 * @param side_panel_open Current side-panel open flag (saved on enter, restored on exit).
 * @return New fullscreen state.
 */
bool toggleFullscreenState(FullscreenOverlayState& state, bool& side_panel_open) noexcept;

/**
 * @brief Records pointer activity, revealing controls and resetting the idle timer.
 * @param state Fullscreen overlay state to update.
 */
void onPointerActivity(FullscreenOverlayState& state) noexcept;

/**
 * @brief Advances the fullscreen auto-hide timer by delta_sec seconds.
 * @param state Fullscreen overlay state to update.
 * @param delta_sec Elapsed frame time in seconds (non-positive or NaN values are ignored).
 */
void tickFullscreenAutoHide(FullscreenOverlayState& state, float delta_sec) noexcept;

}  // namespace iptv::gui
