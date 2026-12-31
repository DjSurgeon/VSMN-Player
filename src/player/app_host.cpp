#include "iptv/player/app_host.hpp"

#include <atomic>
#include <mutex>
#include <utility>

#include "iptv/renderer/opengl_renderer.hpp"

namespace iptv::player {

struct AppHost::Impl {
  AppHostConfig config;
  std::unique_ptr<renderer::OpenGLRenderer> gl_renderer;
  std::atomic<AppHostState> state{AppHostState::Idle};
  std::atomic<uint64_t> rendered_frames{0};
  std::atomic<uint64_t> idle_frames{0};
  mutable std::mutex hooks_mutex;
  std::shared_ptr<const gui::GuiOverlayHooks> hooks;
};

AppHost::AppHost(AppHostConfig config, gui::GuiOverlayHooks initial_hooks)
    : impl_(std::make_unique<Impl>()) {
  impl_->config = std::move(config);
  impl_->hooks = std::make_shared<const gui::GuiOverlayHooks>(std::move(initial_hooks));
  if (!impl_->config.headless) {
    impl_->gl_renderer = std::make_unique<renderer::OpenGLRenderer>(
        impl_->config.width, impl_->config.height, impl_->config.fullscreen, impl_->config.vsync,
        impl_->config.visible);
    Impl* raw = impl_.get();
    gui::GuiOverlayHooks proxy;
    proxy.show_debug_overlay = impl_->config.debug_overlay;
    proxy.initial_channels = impl_->config.initial_channels;
    proxy.initial_channel_index = impl_->config.initial_channel_index;
    proxy.read_telemetry = [raw]() -> gui::PlayerState {
      std::shared_ptr<const gui::GuiOverlayHooks> h;
      {
        std::lock_guard<std::mutex> lock(raw->hooks_mutex);
        h = raw->hooks;
      }
      return (h && h->read_telemetry) ? h->read_telemetry() : gui::PlayerState{};
    };
    proxy.on_set_fullscreen = [raw](bool enabled) {
      if (raw->gl_renderer) {
        raw->gl_renderer->setFullscreen(enabled);
      }
    };
    auto forward_cb = [raw](auto fn) {
      std::shared_ptr<const gui::GuiOverlayHooks> h;
      {
        std::lock_guard<std::mutex> lock(raw->hooks_mutex);
        h = raw->hooks;
      }
      if (h) {
        fn(h->callbacks);
      }
    };
    proxy.callbacks.on_play = [forward_cb]() {
      forward_cb([](const auto& cb) {
        if (cb.on_play)
          cb.on_play();
      });
    };
    proxy.callbacks.on_pause = [forward_cb]() {
      forward_cb([](const auto& cb) {
        if (cb.on_pause)
          cb.on_pause();
      });
    };
    proxy.callbacks.on_stop = [forward_cb]() {
      forward_cb([](const auto& cb) {
        if (cb.on_stop)
          cb.on_stop();
      });
    };
    proxy.callbacks.on_volume = [forward_cb](float v) {
      forward_cb([v](const auto& cb) {
        if (cb.on_volume)
          cb.on_volume(v);
      });
    };
    proxy.callbacks.on_switch_channel = [forward_cb](const gui::ChannelSwitchResult& res) {
      forward_cb([&res](const auto& cb) {
        if (cb.on_switch_channel)
          cb.on_switch_channel(res);
      });
    };
    proxy.callbacks.on_reconnect = [forward_cb]() {
      forward_cb([](const auto& cb) {
        if (cb.on_reconnect)
          cb.on_reconnect();
      });
    };
    proxy.callbacks.on_select_quality = [forward_cb](int idx) {
      forward_cb([idx](const auto& cb) {
        if (cb.on_select_quality)
          cb.on_select_quality(idx);
      });
    };
    proxy.callbacks.on_select_audio_track = [forward_cb](int idx) {
      forward_cb([idx](const auto& cb) {
        if (cb.on_select_audio_track)
          cb.on_select_audio_track(idx);
      });
    };
    gui::attachGuiOverlay(*impl_->gl_renderer, impl_->config.initial_url, impl_->config.width,
                          impl_->config.height, std::move(proxy));
  }
}

AppHost::~AppHost() = default;
AppHost::AppHost(AppHost&&) noexcept = default;
AppHost& AppHost::operator=(AppHost&&) noexcept = default;

bool AppHost::isWindowOpen() const noexcept {
  if (!impl_ || impl_->state.load(std::memory_order_acquire) == AppHostState::Closed) {
    return false;
  }
  if (impl_->gl_renderer) {
    return !impl_->gl_renderer->shouldClose();
  }
  return true;
}

AppHostState AppHost::state() const noexcept {
  return impl_ ? impl_->state.load(std::memory_order_acquire) : AppHostState::Closed;
}

void AppHost::setState(AppHostState next) noexcept {
  if (impl_) {
    impl_->state.store(next, std::memory_order_release);
  }
}

void AppHost::updateSessionHooks(gui::GuiOverlayHooks hooks) {
  if (!impl_) {
    return;
  }
  auto next = std::make_shared<const gui::GuiOverlayHooks>(std::move(hooks));
  std::lock_guard<std::mutex> lock(impl_->hooks_mutex);
  impl_->hooks = std::move(next);
}

std::shared_ptr<const gui::GuiOverlayHooks> AppHost::activeHooks() const {
  if (!impl_) {
    return {};
  }
  std::lock_guard<std::mutex> lock(impl_->hooks_mutex);
  return impl_->hooks;
}

void AppHost::presentFrame(decoder::DecodedFrame frame) {
  if (!impl_ || !isWindowOpen()) {
    return;
  }
  if (impl_->gl_renderer) {
    impl_->gl_renderer->render(std::move(frame));
  }
  impl_->state.store(AppHostState::Playing, std::memory_order_release);
  impl_->rendered_frames.fetch_add(1, std::memory_order_relaxed);
}

void AppHost::presentIdleFrame() {
  if (!impl_ || !isWindowOpen()) {
    return;
  }
  if (impl_->gl_renderer) {
    impl_->gl_renderer->presentOverlayFrame();
  }
  impl_->idle_frames.fetch_add(1, std::memory_order_relaxed);
}

void AppHost::setFullscreen(bool enabled) {
  if (impl_ && impl_->gl_renderer) {
    impl_->gl_renderer->setFullscreen(enabled);
  }
}

void AppHost::close() noexcept {
  if (!impl_) {
    return;
  }
  impl_->state.store(AppHostState::Closed, std::memory_order_release);
  if (impl_->gl_renderer) {
    impl_->gl_renderer->setOverlayCallback(nullptr);
    impl_->gl_renderer.reset();
  }
}

uint64_t AppHost::renderedFrames() const noexcept {
  return impl_ ? impl_->rendered_frames.load(std::memory_order_relaxed) : 0;
}

uint64_t AppHost::idleFrames() const noexcept {
  return impl_ ? impl_->idle_frames.load(std::memory_order_relaxed) : 0;
}

renderer::OpenGLRenderer* AppHost::renderer() noexcept {
  return impl_ ? impl_->gl_renderer.get() : nullptr;
}

}  // namespace iptv::player
