#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "iptv/decoder/decoded_frame.hpp"
#include "iptv/gui/channel_list_state.hpp"
#include "iptv/gui/gui_session.hpp"

namespace iptv::renderer {
class OpenGLRenderer;
}

namespace iptv::player {

/** @brief Persistent application host lifecycle state across stream transitions. */
enum class AppHostState { Idle, Playing, Stopped, Closed };

/** @brief Configuration for constructing a persistent AppHost window and GUI overlay. */
struct AppHostConfig {
  int width{1280};
  int height{720};
  bool fullscreen{false};
  bool vsync{true};
  bool visible{true};
  bool headless{false};
  std::string initial_url;
  bool debug_overlay{false};
  std::shared_ptr<const std::vector<gui::ChannelEntry>> initial_channels;
  std::size_t initial_channel_index{0};
};

/** @brief Owns the persistent OpenGLRenderer window and GuiSession across stream lifetimes. */
class AppHost {
 public:
  explicit AppHost(AppHostConfig config, gui::GuiOverlayHooks initial_hooks = {});
  ~AppHost();

  AppHost(const AppHost&) = delete;
  AppHost& operator=(const AppHost&) = delete;
  AppHost(AppHost&&) noexcept;
  AppHost& operator=(AppHost&&) noexcept;

  [[nodiscard]] bool isWindowOpen() const noexcept;
  [[nodiscard]] AppHostState state() const noexcept;
  void setState(AppHostState next) noexcept;

  /** @brief Atomically replaces the active stream session hooks without recreating the window. */
  void updateSessionHooks(gui::GuiOverlayHooks hooks);
  [[nodiscard]] std::shared_ptr<const gui::GuiOverlayHooks> activeHooks() const;

  void presentFrame(decoder::DecodedFrame frame);
  void presentIdleFrame();
  void setFullscreen(bool enabled);
  void close() noexcept;

  [[nodiscard]] uint64_t renderedFrames() const noexcept;
  [[nodiscard]] uint64_t idleFrames() const noexcept;
  [[nodiscard]] renderer::OpenGLRenderer* renderer() noexcept;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace iptv::player
