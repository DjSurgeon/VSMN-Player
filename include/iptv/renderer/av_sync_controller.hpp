#pragma once

#include <atomic>
#include <cmath>
#include <cstdint>

namespace iptv::renderer {

enum class SyncAction {
  InSync,
  SpeedUpAudio,
  SlowDownAudio,
  DropVideoFrame,
  RepeatVideoFrame,
  DiscontinuityReset
};

/**
 * @brief Thread-safe A/V Synchronization Controller.
 *
 * Implements audio-master or hybrid lip-sync tracking.
 * Calculates clock drift between video and audio presentation timestamps.
 * Provides smoothed speed ratio adjustments (with hysteresis) and frame drop decisions.
 */
class AVSyncController {
 public:
  static constexpr int64_t kDefaultToleranceMs = 100;
  static constexpr int64_t kDefaultHysteresisMs = 50;
  static constexpr int64_t kDefaultDropThresholdMs = 200;
  static constexpr int64_t kDefaultDiscontinuityThresholdMs = 1000;

  explicit AVSyncController(int64_t tolerance_ms = kDefaultToleranceMs,
                            int64_t hysteresis_ms = kDefaultHysteresisMs,
                            int64_t drop_threshold_ms = kDefaultDropThresholdMs,
                            int64_t discontinuity_threshold_ms = kDefaultDiscontinuityThresholdMs)
      : tolerance_ms_(tolerance_ms),
        hysteresis_ms_(hysteresis_ms),
        drop_threshold_ms_(drop_threshold_ms),
        discontinuity_threshold_ms_(discontinuity_threshold_ms) {}

  ~AVSyncController() = default;

  AVSyncController(const AVSyncController&) = delete;
  AVSyncController& operator=(const AVSyncController&) = delete;

  AVSyncController(AVSyncController&&) noexcept = default;
  AVSyncController& operator=(AVSyncController&&) noexcept = default;

  void updateVideoPts(int64_t pts_ms) noexcept {
    video_pts_ms_.store(pts_ms, std::memory_order_release);
    has_video_.store(true, std::memory_order_release);
  }

  void updateAudioPts(int64_t pts_ms) noexcept {
    audio_pts_ms_.store(pts_ms, std::memory_order_release);
    has_audio_.store(true, std::memory_order_release);
  }

  void reset() noexcept {
    video_pts_ms_.store(0, std::memory_order_relaxed);
    audio_pts_ms_.store(0, std::memory_order_relaxed);
    has_video_.store(false, std::memory_order_relaxed);
    has_audio_.store(false, std::memory_order_relaxed);
    speed_ratio_.store(1.0, std::memory_order_relaxed);
  }

  int64_t calculateSyncErrorMs() const noexcept {
    if (!has_video_.load(std::memory_order_acquire) || !has_audio_.load(std::memory_order_acquire)) {
      return 0;
    }
    return video_pts_ms_.load(std::memory_order_acquire) - audio_pts_ms_.load(std::memory_order_acquire);
  }

  double getAudioSpeedRatio() noexcept {
    if (!has_video_.load(std::memory_order_acquire) || !has_audio_.load(std::memory_order_acquire)) {
      return 1.0;
    }

    const int64_t error = calculateSyncErrorMs();

    // Check for extreme discontinuity (> 1000ms): trigger soft reset
    if (std::abs(error) > discontinuity_threshold_ms_) {
      speed_ratio_.store(1.0, std::memory_order_relaxed);
      return 1.0;
    }

    double current_ratio = speed_ratio_.load(std::memory_order_relaxed);

    // Hysteresis deadband: return to 1.0 when within hysteresis band
    if (std::abs(error) <= hysteresis_ms_) {
      current_ratio = 1.0;
    } else if (error > tolerance_ms_) {
      // Video is ahead of audio: speed up audio to catch up
      current_ratio = 1.05;
    } else if (error < -tolerance_ms_) {
      // Audio is ahead of video: slow down audio to let video catch up
      current_ratio = 0.95;
    }

    speed_ratio_.store(current_ratio, std::memory_order_relaxed);
    return current_ratio;
  }

  bool shouldDropVideoFrame(int64_t frame_pts_ms) noexcept {
    if (!has_audio_.load(std::memory_order_acquire)) {
      return false;
    }

    const int64_t audio_pts = audio_pts_ms_.load(std::memory_order_acquire);
    const int64_t error = frame_pts_ms - audio_pts;

    // Discontinuity check: don't drop if discontinuous
    if (std::abs(error) > discontinuity_threshold_ms_) {
      return false;
    }

    // If frame is lagging audio by more than drop_threshold (e.g. frame is >200ms late), drop it
    // Note: If frame_pts < audio_pts - drop_threshold, video frame is far in the past.
    return error < -drop_threshold_ms_;
  }

  bool shouldRepeatVideoFrame(int64_t frame_pts_ms) noexcept {
    if (!has_audio_.load(std::memory_order_acquire)) {
      return false;
    }

    const int64_t audio_pts = audio_pts_ms_.load(std::memory_order_acquire);
    const int64_t error = frame_pts_ms - audio_pts;

    if (std::abs(error) > discontinuity_threshold_ms_) {
      return false;
    }

    // Video frame is too far in future relative to audio clock (> drop_threshold)
    return error > drop_threshold_ms_;
  }

  bool isSynchronized() const noexcept {
    if (!has_video_.load(std::memory_order_acquire) || !has_audio_.load(std::memory_order_acquire)) {
      return true;
    }
    return std::abs(calculateSyncErrorMs()) <= tolerance_ms_;
  }

 private:
  int64_t tolerance_ms_{kDefaultToleranceMs};
  int64_t hysteresis_ms_{kDefaultHysteresisMs};
  int64_t drop_threshold_ms_{kDefaultDropThresholdMs};
  int64_t discontinuity_threshold_ms_{kDefaultDiscontinuityThresholdMs};

  std::atomic<int64_t> video_pts_ms_{0};
  std::atomic<int64_t> audio_pts_ms_{0};
  std::atomic<bool> has_video_{false};
  std::atomic<bool> has_audio_{false};
  std::atomic<double> speed_ratio_{1.0};
};

}  // namespace iptv::renderer
