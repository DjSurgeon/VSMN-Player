#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "iptv/gui/channel_list_state.hpp"

namespace iptv::player {

class AppHost;

/** @brief Configuration parameters for initializing and running PlayerPipeline. */
struct PlayerConfig {
  std::string url;            ///< Media source URL (supports |User-Agent=|Referer= pipe headers).
  bool headless{false};       ///< Run without creating an OpenGL window.
  bool debug_overlay{false};  ///< Show live telemetry/debug HUD overlay (--debug).
  int duration_sec{0};        ///< Playback duration limit in seconds (0 = unlimited).
  int timeout_ms{10000};      ///< Network connection and read timeout in milliseconds.
  std::string user_agent{"Mozilla/5.0 (VSMN-Player/1.0)"};  ///< Default HTTP User-Agent header.
  int window_width{1280};                                   ///< Initial window width in pixels.
  int window_height{720};                                   ///< Initial window height in pixels.
  std::shared_ptr<const std::vector<gui::ChannelEntry>> initial_channels;  ///< Pre-parsed channels.
  std::size_t initial_channel_index{0};                                    ///< Active channel idx.
  AppHost* host{nullptr};  ///< Optional persistent AppHost.
};

/** @brief Runtime playback telemetry snapshot reported by PlayerPipeline. */
struct PlayerStats {
  size_t frames_rendered{0};       ///< Total video frames rendered.
  double current_fps{0.0};         ///< Measured rendering frame rate in frames per second.
  int64_t sync_error_ms{0};        ///< Audio-video sync error in milliseconds.
  uint64_t buffer_underruns{0};    ///< Cumulative audio buffer underrun count.
  std::string active_video_codec;  ///< Name of the active video codec.
  std::string active_audio_codec;  ///< Name of the active audio codec.
};

/** @brief End-to-end IPTV playback pipeline orchestrating network, demux, decode, sync, and render
 * stages. */
class PlayerPipeline {
 public:
  /** @brief Constructs the pipeline with the given configuration.
   *  @param config Pipeline configuration (moved). */
  explicit PlayerPipeline(PlayerConfig config);

  /** @brief Stops playback threads and releases all pipeline resources. */
  ~PlayerPipeline();

  PlayerPipeline(const PlayerPipeline&) = delete;
  PlayerPipeline& operator=(const PlayerPipeline&) = delete;
  PlayerPipeline(PlayerPipeline&&) = delete;
  PlayerPipeline& operator=(PlayerPipeline&&) = delete;

  /** @brief Runs the playback loop until stop_flag is set or duration_sec elapses.
   *  @param stop_flag External atomic flag signaling graceful shutdown. */
  void run(std::atomic<bool>& stop_flag);

  /** @brief Stops the active pipeline session and joins worker threads. */
  void stop();

  /** @brief Returns a thread-safe snapshot of current playback statistics.
   *  @return Current PlayerStats metrics. */
  [[nodiscard]] PlayerStats getStats() const;

  /** @brief Atomically retrieves and clears a pending hot-switch target URL if any.
   *  @return Pending next URL/playlist submitted from GUI, or std::nullopt. */
  [[nodiscard]] std::optional<std::string> takeNextUrl();

 private:
  struct Impl;
  std::unique_ptr<Impl> pimpl_;
};

}  // namespace iptv::player
