#include "pipeline_gui_bridge.hpp"

#include "iptv/gui/gui_session.hpp"
#include "iptv/player/app_host.hpp"
#include "iptv/renderer/opengl_renderer.hpp"
#include "iptv/renderer/sdl_audio_renderer.hpp"

namespace iptv::player::internal {

void attachPipelineGui(PipelineGuiContext ctx) {
  auto c = std::make_shared<PipelineGuiContext>(std::move(ctx));
  gui::GuiOverlayHooks hooks;
  hooks.show_debug_overlay = c->config.debug_overlay;
  hooks.initial_channels = c->config.initial_channels;
  hooks.initial_channel_index = c->config.initial_channel_index;
  hooks.read_telemetry = [c]() {
    const auto st = c->read_stats();
    return gui::PlayerState{gui::PlayerStatus::Playing,
                            std::nullopt,
                            1.0f,
                            st.current_fps,
                            st.sync_error_ms,
                            st.buffer_underruns,
                            0,
                            0,
                            st.active_video_codec,
                            st.active_audio_codec,
                            std::nullopt,
                            {},
                            -1,
                            {},
                            0};
  };
  hooks.callbacks.on_stop = [c]() {
    c->paused.store(true, std::memory_order_release);
    if (c->audio_renderer) {
      c->audio_renderer->pause();
    }
  };
  hooks.callbacks.on_load_playlist = [c](const std::string& u) {
    {
      std::lock_guard<std::mutex> lk(c->next_url_mtx);
      c->pending_next_url = u;
    }
    c->stop_flag.store(true, std::memory_order_release);
    c->abort_video_buffer();
  };
  hooks.callbacks.on_switch_channel = [c](const gui::ChannelSwitchResult& sw) {
    {
      std::lock_guard<std::mutex> lk(c->next_url_mtx);
      c->pending_next_url = sw.target_url;
    }
    c->paused.store(false, std::memory_order_release);
    c->stop_flag.store(true, std::memory_order_release);
    c->abort_video_buffer();
  };
  hooks.callbacks.on_volume = [c](float v) {
    if (c->audio_renderer) {
      c->audio_renderer->setVolume(v);
    }
  };
  hooks.callbacks.on_pause = [c]() {
    c->paused.store(true, std::memory_order_release);
    if (c->audio_renderer) {
      c->audio_renderer->pause();
    }
  };
  hooks.callbacks.on_play = [c]() {
    c->paused.store(false, std::memory_order_release);
    if (c->audio_renderer) {
      c->audio_renderer->play();
    }
  };
  if (c->config.host != nullptr) {
    c->config.host->updateSessionHooks(std::move(hooks));
  } else if (c->gl_renderer != nullptr) {
    gui::attachGuiOverlay(*c->gl_renderer, c->config.url, c->config.window_width,
                          c->config.window_height, std::move(hooks));
  }
}

}  // namespace iptv::player::internal
