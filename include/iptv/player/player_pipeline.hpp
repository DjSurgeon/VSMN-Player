#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>

namespace iptv::player {

struct PlayerConfig {
  std::string url;
  bool headless{false};
  int duration_sec{0};
  int timeout_ms{10000};
  std::string user_agent{"Mozilla/5.0 (VSMN-Player/1.0)"};
  int window_width{1280};
  int window_height{720};
};

struct PlayerStats {
  size_t frames_rendered{0};
  double current_fps{0.0};
  int64_t sync_error_ms{0};
  uint64_t buffer_underruns{0};
  std::string active_video_codec;
  std::string active_audio_codec;
};

class PlayerPipeline {
 public:
  explicit PlayerPipeline(PlayerConfig config);
  ~PlayerPipeline();

  PlayerPipeline(const PlayerPipeline&) = delete;
  PlayerPipeline& operator=(const PlayerPipeline&) = delete;
  PlayerPipeline(PlayerPipeline&&) = delete;
  PlayerPipeline& operator=(PlayerPipeline&&) = delete;

  void run(std::atomic<bool>& stop_flag);
  void stop();
  PlayerStats getStats() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> pimpl_;
};

}  // namespace iptv::player