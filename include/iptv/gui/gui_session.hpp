#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "iptv/gui/channel_list_state.hpp"
#include "iptv/gui/channel_switch_controller.hpp"
#include "iptv/gui/error_notification.hpp"
#include "iptv/gui/fullscreen_overlay_controller.hpp"
#include "iptv/gui/gui_layout.hpp"
#include "iptv/gui/imgui_overlay.hpp"
#include "iptv/gui/loading_overlay.hpp"
#include "iptv/gui/osd_overlay.hpp"
#include "iptv/gui/player_state.hpp"
#include "iptv/gui/playlist_url_input.hpp"
#include "iptv/gui/ui_command_dispatcher.hpp"
namespace iptv::renderer {
class OpenGLRenderer;
}
namespace iptv::gui {

/** @brief Composes all GUI components into a single session. */
class GuiSession {
 public:
  explicit GuiSession(void* native_window, const std::string& initial_url,
                      bool debug_overlay = false,
                      std::shared_ptr<const std::vector<ChannelEntry>> initial_channels = {},
                      std::size_t initial_channel_index = 0);

  /** @brief Renders a frame. */
  void renderFrame(float window_width, float window_height, float delta_sec,
                   const PlayerState& telemetry, const PlaybackActionCallbacks& callbacks,
                   const std::function<void(bool)>& on_set_fullscreen = {});

 private:
  ImGuiOverlay overlay_;
  ChannelListState channel_list_;
  PlaylistUrlInputState url_input_;
  ErrorNotificationState error_notif_;
  ChannelSwitchController switch_ctrl_;
  LayoutConfig layout_cfg_{};
  FullscreenOverlayState fullscreen_state_{};
  LoadingOverlayState loading_overlay_{};
  OsdOverlayState osd_state_{};
  UiTheme active_theme_{UiTheme::Dark};
  PlayerState ui_state_{};
  float last_unmuted_volume_{1.0f};
  bool debug_overlay_{false};
};

/** @brief Telemetry provider and playback callbacks bound to a live GuiSession overlay. */
struct GuiOverlayHooks {
  std::function<PlayerState()> read_telemetry;  ///< Supplies per-frame PlayerState snapshot.
  PlaybackActionCallbacks callbacks;            ///< Handles user-triggered UiCommands.
  bool show_debug_overlay{false};               ///< Enables live telemetry/debug HUD (--debug).
  std::shared_ptr<const std::vector<ChannelEntry>> initial_channels;  ///< Pre-parsed channels.
  std::size_t initial_channel_index{0};                               ///< Active channel index.
  std::function<void(bool)> on_set_fullscreen;                        ///< Toggles GLFW fullscreen.
};

/** @brief Attaches a GuiSession overlay callback to an active OpenGLRenderer window. */
void attachGuiOverlay(renderer::OpenGLRenderer& renderer, const std::string& initial_url,
                      int window_width, int window_height, GuiOverlayHooks hooks);
}  // namespace iptv::gui
