#include "iptv/gui/gui_session.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstring>
#include <memory>

#include "iptv/gui/channel_list_panel.hpp"
#include "iptv/gui/playback_controls_bar.hpp"
#include "iptv/gui/telemetry_status_bar.hpp"
#include "iptv/gui/ui_commands.hpp"
#include "iptv/renderer/opengl_renderer.hpp"

namespace iptv::gui {

GuiSession::GuiSession(void* native_window, const std::string& initial_url, bool debug_overlay,
                       std::shared_ptr<const std::vector<ChannelEntry>> initial_channels,
                       std::size_t initial_channel_index)
    : debug_overlay_(debug_overlay) {
  overlay_.initialize(static_cast<GLFWwindow*>(native_window));
  if (!initial_url.empty()) {
    const std::size_t cap = url_input_.url_buffer.size();
    const std::size_t max_copy = (cap > 0) ? cap - 1 : 0;
    const std::size_t n = std::min(initial_url.size(), max_copy);
    if (n > 0) {
      std::memcpy(url_input_.url_buffer.data(), initial_url.data(), n);
    }
    if (cap > 0) {
      url_input_.url_buffer[cap - 1] = '\0';
    }
    ui_state_.status = PlayerStatus::Playing;
  }
  if (initial_channels && !initial_channels->empty()) {
    channel_list_.channels = *initial_channels;
    ui_state_.current_channel_index =
        std::min(initial_channel_index, channel_list_.channels.size() - 1);
  } else if (!initial_url.empty()) {
    channel_list_.channels.push_back(ChannelEntry{"Current Stream", initial_url, "Live"});
    ui_state_.current_channel_index = 0;
  }
}

void GuiSession::renderFrame(float window_width, float window_height, float delta_sec,
                             const PlayerState& telemetry,
                             const PlaybackActionCallbacks& callbacks) {
  ui_state_.fps = telemetry.fps;
  ui_state_.sync_error_ms = telemetry.sync_error_ms;
  ui_state_.underruns = telemetry.underruns;
  ui_state_.dropped_bytes = telemetry.dropped_bytes;
  ui_state_.bitrate_kbps = telemetry.bitrate_kbps;
  ui_state_.active_video_codec = telemetry.active_video_codec;
  ui_state_.active_audio_codec = telemetry.active_audio_codec;
  ui_state_.last_error = telemetry.last_error;
  if (ui_state_.status != PlayerStatus::Paused && ui_state_.status != PlayerStatus::Stopped) {
    ui_state_.status = telemetry.status;
  }
  syncErrorNotification(ui_state_, error_notif_);
  tickErrorNotification(error_notif_, delta_sec);
  overlay_.beginFrame();
  const MainLayout layout = computeMainLayout(window_width, window_height, layout_cfg_);
  UiCommands commands;
  if (layout.side_panel.width > 0.0f && layout.side_panel.height > 0.0f) {
    ImGui::SetNextWindowPos(ImVec2(layout.side_panel.x, layout.side_panel.y));
    ImGui::SetNextWindowSize(ImVec2(layout.side_panel.width, 64.0f));
    ImGui::Begin("##PlaylistUrlBox", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize);
    renderPlaylistUrlInput(url_input_, commands);
    ImGui::End();
    drawChannelListPanel({layout.side_panel.x, layout.side_panel.y + 64.0f, layout.side_panel.width,
                          std::max(0.0f, layout.side_panel.height - 64.0f)},
                         channel_list_, ui_state_.current_channel_index, channel_list_.filter,
                         commands);
  }
  renderPlaybackControlsBar(ui_state_, layout.bottom_bar, commands, last_unmuted_volume_);
  if (debug_overlay_) {
    renderTelemetryStatusBar(ui_state_);
  }
  renderErrorNotification(error_notif_, layout.video);
  overlay_.endFrame();
  if (commands.toggle_side_panel) {
    layout_cfg_.side_panel_open = !layout_cfg_.side_panel_open;
  }
  if (!commands.empty()) {
    dispatchUiCommands(commands, channel_list_, switch_ctrl_, ui_state_, callbacks);
  }
}

void attachGuiOverlay(renderer::OpenGLRenderer& renderer, const std::string& initial_url,
                      int window_width, int window_height, GuiOverlayHooks hooks) {
  void* win = renderer.nativeWindow();
  if (win == nullptr) {
    return;
  }
  auto gui = std::make_shared<GuiSession>(win, initial_url, hooks.show_debug_overlay,
                                          hooks.initial_channels, hooks.initial_channel_index);
  auto shared_hooks = std::make_shared<GuiOverlayHooks>(std::move(hooks));
  renderer.setOverlayCallback([gui, shared_hooks, window_width, window_height]() {
    PlayerState ps = shared_hooks->read_telemetry ? shared_hooks->read_telemetry() : PlayerState{};
    gui->renderFrame(static_cast<float>(window_width), static_cast<float>(window_height),
                     1.0f / 60.0f, ps, shared_hooks->callbacks);
  });
}

}  // namespace iptv::gui
