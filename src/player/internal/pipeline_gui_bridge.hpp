#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <optional>
#include <string>

#include "iptv/player/player_pipeline.hpp"

namespace iptv::renderer {
class OpenGLRenderer;
class SdlAudioRenderer;
}  // namespace iptv::renderer

namespace iptv::player::internal {

struct PipelineGuiContext {
  renderer::OpenGLRenderer* gl_renderer{nullptr};
  renderer::SdlAudioRenderer* audio_renderer{nullptr};
  const PlayerConfig& config;
  std::atomic<bool>& paused;
  std::atomic<bool>& stop_flag;
  std::mutex& next_url_mtx;
  std::optional<std::string>& pending_next_url;
  std::function<void()> abort_video_buffer;
  std::function<PlayerStats()> read_stats;
};

void attachPipelineGui(PipelineGuiContext ctx);

}  // namespace iptv::player::internal
