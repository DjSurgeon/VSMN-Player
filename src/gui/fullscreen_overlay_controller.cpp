#include "iptv/gui/fullscreen_overlay_controller.hpp"

#include <cmath>

namespace iptv::gui {

bool setFullscreenState(FullscreenOverlayState& state, bool enabled,
                        bool& side_panel_open) noexcept {
  if (state.fullscreen == enabled) {
    return false;
  }
  state.fullscreen = enabled;
  state.controls_visible = true;
  state.idle_sec = 0.0f;
  if (enabled) {
    state.saved_side_panel_open = side_panel_open;
    side_panel_open = false;
  } else {
    side_panel_open = state.saved_side_panel_open;
  }
  return true;
}

bool toggleFullscreenState(FullscreenOverlayState& state, bool& side_panel_open) noexcept {
  setFullscreenState(state, !state.fullscreen, side_panel_open);
  return state.fullscreen;
}

void onPointerActivity(FullscreenOverlayState& state) noexcept {
  state.idle_sec = 0.0f;
  state.controls_visible = true;
}

void tickFullscreenAutoHide(FullscreenOverlayState& state, float delta_sec) noexcept {
  if (!state.fullscreen) {
    state.idle_sec = 0.0f;
    state.controls_visible = true;
    return;
  }
  if (!std::isfinite(delta_sec) || delta_sec <= 0.0f) {
    return;
  }
  state.idle_sec += delta_sec;
  if (state.idle_sec >= state.auto_hide_sec) {
    state.controls_visible = false;
  }
}

}  // namespace iptv::gui
