#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>

namespace iptv::renderer {

/**
 * @class ClockPacer
 * @brief Thread-safe presentation clock pacer for real-time video/audio pacing.
 * @details Translates stream PTS into wall-clock presentation deadlines, clamps maximum wait
 * times, and recovers gracefully from PTS discontinuities (e.g. HLS segment jumps or wraps).
 */
class ClockPacer {
 public:
  struct PacingDecision {
    int64_t wait_ms{0};
    bool discontinuity{false};
    bool drop_frame{false};
  };

  explicit ClockPacer(int64_t max_wait_ms = 100, int64_t discontinuity_threshold_ms = 500) noexcept;

  void reset() noexcept;
  bool isStarted() const noexcept;
  int64_t basePts() const noexcept;

  PacingDecision evaluate(int64_t pts_ms, std::chrono::steady_clock::time_point now) noexcept;
  PacingDecision evaluateAudioMaster(int64_t video_pts_ms, int64_t audio_pts_ms) noexcept;

  bool wait(int64_t wait_ms, const std::atomic<bool>& stop_flag) const noexcept;

 private:
  int64_t max_wait_ms_{100};
  int64_t discontinuity_threshold_ms_{500};
  bool is_started_{false};
  int64_t base_pts_{0};
  std::chrono::steady_clock::time_point base_wall_time_{};
  int64_t last_video_pts_{0};
  int64_t last_nominal_duration_ms_{33};
};

}  // namespace iptv::renderer
