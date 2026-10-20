#pragma once

/**
 * @file av_sync_controller.hpp
 * \brief Thread-safe A/V Synchronization Controller.
 * \details Implements audio-master or hybrid lip-sync tracking with clock drift calculation,
 * smoothed speed ratio adjustments with hysteresis, and frame drop/repeat decisions.
 * \note Part of the iptv::renderer namespace.
 */
#include <atomic>
#include <cmath>
#include <cstdint>

namespace iptv::renderer {

/**
 * @enum SyncAction
 * \brief Enumeration of A/V synchronization actions.
 * \details Specifies the action to take when synchronization drift exceeds thresholds.
 * - InSync: A/V are within tolerance.
 * - SpeedUpAudio: Video is ahead; increase audio speed.
 * - SlowDownAudio: Audio is ahead; decrease audio speed.
 * - DropVideoFrame: Video frame is too late relative to audio clock.
 * - RepeatVideoFrame: Video frame is too early relative to audio clock.
 * - DiscontinuityReset: Timestamp discontinuity detected.
 */
enum class SyncAction {
  InSync,
  SpeedUpAudio,
  SlowDownAudio,
  DropVideoFrame,
  RepeatVideoFrame,
  DiscontinuityReset
};

/**
 * @class AVSyncController
 * \brief Thread-safe A/V Synchronization Controller.
 * \details Implements audio-master or hybrid lip-sync tracking. Calculates clock drift
 * between video and audio presentation timestamps. Provides smoothed speed ratio
 * adjustments (with hysteresis) and frame drop/repeat decisions.
 * \note All public member functions are thread-safe and noexcept.
 */
class AVSyncController {
 public:
  /**
   * @brief Tolerance threshold in milliseconds.
   */
  static constexpr int64_t kDefaultToleranceMs = 100;
  /**
   * @brief Hysteresis bandwidth in milliseconds.
   */
  static constexpr int64_t kDefaultHysteresisMs = 50;
  /**
   * @brief Drop frame threshold in milliseconds.
   */
  static constexpr int64_t kDefaultDropThresholdMs = 200;
  /**
   * @brief Discontinuity detection threshold in milliseconds.
   */
  static constexpr int64_t kDefaultDiscontinuityThresholdMs = 1000;

  /**
   * @brief Constructs an AVSyncController with specified thresholds.
   * @param [in] tolerance_ms Tolerance threshold in milliseconds.
   * @param [in] hysteresis_ms Hysteresis bandwidth in milliseconds.
   * @param [in] drop_threshold_ms Drop frame threshold in milliseconds.
   * @param [in] discontinuity_threshold_ms Discontinuity detection threshold in milliseconds.
   * @throws Nothing.
   */
  explicit AVSyncController(int64_t tolerance_ms = kDefaultToleranceMs,
                            int64_t hysteresis_ms = kDefaultHysteresisMs,
                            int64_t drop_threshold_ms = kDefaultDropThresholdMs,
                            int64_t discontinuity_threshold_ms = kDefaultDiscontinuityThresholdMs)
      : tolerance_ms_(tolerance_ms),
        hysteresis_ms_(hysteresis_ms),
        drop_threshold_ms_(drop_threshold_ms),
        discontinuity_threshold_ms_(discontinuity_threshold_ms) {}

  /**
   * @brief Destructor. Defaulted.
   * @throws Nothing.
   */
  ~AVSyncController() = default;

  /**
   * @brief Copy constructor deleted.
   * @throws Nothing.
   */
  AVSyncController(const AVSyncController&) = delete;
  /**
   * @brief Copy assignment operator deleted.
   * @return Reference to this object.
   * @throws Nothing.
   */
  AVSyncController& operator=(const AVSyncController&) = delete;

  /**
   * @brief Move constructor.
   * @throws Nothing.
   */
  AVSyncController(AVSyncController&&) noexcept = default;
  /**
   * @brief Move assignment operator.
   * @return Reference to this object.
   * @throws Nothing.
   */
  AVSyncController& operator=(AVSyncController&&) noexcept = default;

  /**
   * @brief Updates the video presentation timestamp.
   * @param [in] pts_ms Video PTS in milliseconds.
   * @throws Nothing.
   */
  void updateVideoPts(int64_t pts_ms) noexcept {
    video_pts_ms_.store(pts_ms, std::memory_order_release);
    has_video_.store(true, std::memory_order_release);
  }

  /**
   * @brief Updates the audio presentation timestamp.
   * @param [in] pts_ms Audio PTS in milliseconds.
   * @throws Nothing.
   */
  void updateAudioPts(int64_t pts_ms) noexcept {
    audio_pts_ms_.store(pts_ms, std::memory_order_release);
    has_audio_.store(true, std::memory_order_release);
  }

  /**
   * @brief Resets all synchronization state to initial values.
   * @throws Nothing.
   */
  void reset() noexcept {
    video_pts_ms_.store(0, std::memory_order_relaxed);
    audio_pts_ms_.store(0, std::memory_order_relaxed);
    has_video_.store(false, std::memory_order_relaxed);
    has_audio_.store(false, std::memory_order_relaxed);
    speed_ratio_.store(1.0, std::memory_order_relaxed);
  }

  /**
   * @brief Calculates the synchronization error between video and audio PTS.
   * @return Synchronization error in milliseconds. Zero if either PTS is unavailable.
   * @throws Nothing.
   */
  int64_t calculateSyncErrorMs() const noexcept {
    if (!has_video_.load(std::memory_order_acquire) ||
        !has_audio_.load(std::memory_order_acquire)) {
      return 0;
    }
    return video_pts_ms_.load(std::memory_order_acquire) -
           audio_pts_ms_.load(std::memory_order_acquire);
  }

  /**
   * @brief Gets the current audio speed ratio adjustment.
   * @return Current speed ratio. 1.0 means normal speed.
   * @throws Nothing.
   * @note Applies hysteresis and discontinuity handling.
   */
  double getAudioSpeedRatio() noexcept {
    if (!has_video_.load(std::memory_order_acquire) ||
        !has_audio_.load(std::memory_order_acquire)) {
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

  /**
   * @brief Determines if a video frame should be dropped.
   * @param [in] frame_pts_ms Presentation timestamp of the video frame in milliseconds.
   * @return True if the frame should be dropped.
   * @throws Nothing.
   * @note Frame is dropped if it lags the audio clock by more than the drop threshold.
   */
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

  /**
   * @brief Determines if a video frame should be repeated.
   * @param [in] frame_pts_ms Presentation timestamp of the video frame in milliseconds.
   * @return True if the frame should be repeated.
   * @throws Nothing.
   * @note Frame is repeated if it gets too far ahead of the audio clock.
   */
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

  /**
   * @brief Checks if A/V are considered synchronized.
   * @return True if the absolute sync error is within the tolerance threshold.
   * @throws Nothing.
   * @note Returns true if either video or audio PTS has not yet been received.
   */
  bool isSynchronized() const noexcept {
    if (!has_video_.load(std::memory_order_acquire) ||
        !has_audio_.load(std::memory_order_acquire)) {
      return true;
    }
    return std::abs(calculateSyncErrorMs()) <= tolerance_ms_;
  }

 private:
  /**
   * @brief Tolerance threshold in milliseconds.
   */
  int64_t tolerance_ms_{kDefaultToleranceMs};
  /**
   * @brief Hysteresis bandwidth in milliseconds.
   */
  int64_t hysteresis_ms_{kDefaultHysteresisMs};
  /**
   * @brief Drop frame threshold in milliseconds.
   */
  int64_t drop_threshold_ms_{kDefaultDropThresholdMs};
  /**
   * @brief Discontinuity detection threshold in milliseconds.
   */
  int64_t discontinuity_threshold_ms_{kDefaultDiscontinuityThresholdMs};

  /**
   * @brief Video presentation timestamp in milliseconds (thread-safe atomic).
   */
  std::atomic<int64_t> video_pts_ms_{0};
  /**
   * @brief Audio presentation timestamp in milliseconds (thread-safe atomic).
   */
  std::atomic<int64_t> audio_pts_ms_{0};
  /**
   * @brief Flag indicating if video PTS has been set.
   */
  std::atomic<bool> has_video_{false};
  /**
   * @brief Flag indicating if audio PTS has been set.
   */
  std::atomic<bool> has_audio_{false};
  /**
   * @brief Current audio speed ratio adjustment.
   */
  std::atomic<double> speed_ratio_{1.0};
};

}  // namespace iptv::renderer
