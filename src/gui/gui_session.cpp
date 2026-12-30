#include "iptv/gui/gui_session.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstring>
#include <memory>

#include "iptv/gui/channel_list_panel.hpp"
#include "iptv/gui/config_store.hpp"
#include "iptv/gui/favorites_store.hpp"
#include "iptv/gui/keyboard_shortcuts.hpp"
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
  channel_list_.favorite_urls = loadFavorites(defaultFavoritesPath());
  const AppConfig startup_cfg = loadAppConfig(defaultConfigPath());
  layout_cfg_.side_panel_width = clampSidePanelWidth(startup_cfg.side_panel_width, 1280.0f);
  active_theme_ = themeFromString(startup_cfg.theme);
  applyImGuiTheme(active_theme_);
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
                             const PlayerState& telemetry, const PlaybackActionCallbacks& callbacks,
                             const std::function<void(bool)>& on_set_fullscreen) {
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
  tickOsd(osd_state_, delta_sec);
  overlay_.beginFrame();
  const ImGuiIO& io = ImGui::GetIO();
  if (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f) {
    onPointerActivity(fullscreen_state_);
  }
  tickFullscreenAutoHide(fullscreen_state_, delta_sec);
  const float actual_w = (io.DisplaySize.x > 0.0f) ? io.DisplaySize.x : window_width;
  const float actual_h = (io.DisplaySize.y > 0.0f) ? io.DisplaySize.y : window_height;
  const MainLayout layout = computeMainLayout(actual_w, actual_h, layout_cfg_);
  const bool in_video = !io.WantCaptureMouse && io.MousePos.x >= layout.video.x &&
                        io.MousePos.x <= layout.video.x + layout.video.width &&
                        io.MousePos.y >= layout.video.y &&
                        io.MousePos.y <= layout.video.y + layout.video.height;
  bool fs_changed = false;
  if (!io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_F, false)) {
    toggleFullscreenState(fullscreen_state_, layout_cfg_.side_panel_open);
    fs_changed = true;
  } else if (fullscreen_state_.fullscreen && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
    fs_changed = setFullscreenState(fullscreen_state_, false, layout_cfg_.side_panel_open);
  } else if (in_video && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
    toggleFullscreenState(fullscreen_state_, layout_cfg_.side_panel_open);
    fs_changed = true;
  }
  if (fs_changed && on_set_fullscreen) {
    on_set_fullscreen(fullscreen_state_.fullscreen);
  }
  UiCommands commands;
  if (!io.WantTextInput) {
    const std::size_t ch_count = channel_list_.channels.size();
    if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) {
      applyKeyboardShortcut(ShortcutKey::Space, ui_state_, ch_count, last_unmuted_volume_,
                            commands);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_M, false)) {
      applyKeyboardShortcut(ShortcutKey::Mute, ui_state_, ch_count, last_unmuted_volume_, commands);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow, true)) {
      applyKeyboardShortcut(ShortcutKey::VolumeUp, ui_state_, ch_count, last_unmuted_volume_,
                            commands);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow, true)) {
      applyKeyboardShortcut(ShortcutKey::VolumeDown, ui_state_, ch_count, last_unmuted_volume_,
                            commands);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_PageUp, false)) {
      applyKeyboardShortcut(ShortcutKey::ChannelNext, ui_state_, ch_count, last_unmuted_volume_,
                            commands);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_PageDown, false)) {
      applyKeyboardShortcut(ShortcutKey::ChannelPrev, ui_state_, ch_count, last_unmuted_volume_,
                            commands);
    }
    if (commands.volume.has_value()) {
      const int pct = static_cast<int>(clampVolume(*commands.volume) * 100.0f + 0.5f);
      triggerOsd(osd_state_, pct <= 0 ? "Muted" : ("Volume: " + std::to_string(pct) + "%"));
    }
    if (commands.selected_channel.has_value() &&
        *commands.selected_channel < channel_list_.channels.size()) {
      triggerOsd(osd_state_, "CH: " + channel_list_.channels[*commands.selected_channel].name);
    }
  }
  if (layout.side_panel.width > 0.0f && layout.side_panel.height > 0.0f) {
    ImGui::SetNextWindowPos(ImVec2(layout.side_panel.x - 3.0f, layout.side_panel.y));
    ImGui::SetNextWindowSize(ImVec2(6.0f, layout.side_panel.height));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    if (ImGui::Begin("##SidePanelSplitterWin", nullptr,
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                         ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground |
                         ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings)) {
      ImGui::InvisibleButton("##SidePanelSplitter", ImVec2(6.0f, layout.side_panel.height));
      if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
      }
      if (ImGui::IsItemActive() && io.MouseDelta.x != 0.0f) {
        layout_cfg_.side_panel_width =
            clampSidePanelWidth(layout_cfg_.side_panel_width - io.MouseDelta.x, actual_w);
      }
      if (ImGui::IsItemDeactivatedAfterEdit()) {
        const auto cfg_path = defaultConfigPath();
        AppConfig cfg = loadAppConfig(cfg_path);
        cfg.side_panel_width = layout_cfg_.side_panel_width;
        saveAppConfig(cfg_path, cfg);
      }
    }
    ImGui::End();
    ImGui::PopStyleVar();
    ImGui::SetNextWindowPos(ImVec2(layout.side_panel.x, layout.side_panel.y));
    ImGui::SetNextWindowSize(ImVec2(layout.side_panel.width, 64.0f));
    ImGui::Begin("##PlaylistUrlBox", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize);
    renderPlaylistUrlInput(url_input_, commands);
    ImGui::End();
    const std::size_t fav_before = channel_list_.favorite_urls.size();
    drawChannelListPanel({layout.side_panel.x, layout.side_panel.y + 64.0f, layout.side_panel.width,
                          std::max(0.0f, layout.side_panel.height - 64.0f)},
                         channel_list_, ui_state_.current_channel_index, channel_list_.filter,
                         commands);
    if (channel_list_.favorite_urls.size() != fav_before) {
      saveFavorites(defaultFavoritesPath(), channel_list_.favorite_urls);
    }
  }
  if (fullscreen_state_.controls_visible) {
    renderPlaybackControlsBar(ui_state_, layout.bottom_bar, commands, last_unmuted_volume_);
  }
  if (commands.toggle_theme) {
    active_theme_ = toggleTheme(active_theme_);
    applyImGuiTheme(active_theme_);
    const auto cfg_path = defaultConfigPath();
    AppConfig cfg = loadAppConfig(cfg_path);
    cfg.theme = std::string(themeToString(active_theme_));
    saveAppConfig(cfg_path, cfg);
    triggerOsd(osd_state_, active_theme_ == UiTheme::Light ? "Theme: Light" : "Theme: Dark");
  }
  renderOsdOverlay(osd_state_, layout.video);
  if (debug_overlay_) {
    renderTelemetryStatusBar(ui_state_);
  }
  const auto load_mode =
      updateLoadingOverlay(loading_overlay_, ui_state_, channel_list_.loading, delta_sec);
  renderLoadingOverlay(load_mode, loading_overlay_, layout.video, commands);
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
  if (!hooks.on_set_fullscreen) {
    hooks.on_set_fullscreen = [&renderer](bool enabled) { renderer.setFullscreen(enabled); };
  }
  auto gui = std::make_shared<GuiSession>(win, initial_url, hooks.show_debug_overlay,
                                          hooks.initial_channels, hooks.initial_channel_index);
  auto shared_hooks = std::make_shared<GuiOverlayHooks>(std::move(hooks));
  renderer.setOverlayCallback([gui, shared_hooks, window_width, window_height]() {
    PlayerState ps = shared_hooks->read_telemetry ? shared_hooks->read_telemetry() : PlayerState{};
    gui->renderFrame(static_cast<float>(window_width), static_cast<float>(window_height),
                     1.0f / 60.0f, ps, shared_hooks->callbacks, shared_hooks->on_set_fullscreen);
  });
}

}  // namespace iptv::gui
