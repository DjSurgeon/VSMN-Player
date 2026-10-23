#include "iptv/renderer/clock_pacer.hpp"

#include <algorithm>
#include <thread>

namespace iptv::renderer {

ClockPacer::ClockPacer(int64_t max_wait_ms, int64_t discontinuity_threshold_ms) noexcept
    : max_wait_ms_(max_wait_ms), discontinuity_threshold_ms_(discontinuity_threshold_ms) {}

void ClockPacer::reset() noexcept {
  is_started_ = false;
  base_pts_ = 0;
  base_wall_time_ = std::chrono::steady_clock::time_point{};
}

bool ClockPacer::isStarted() const noexcept { return is_started_; }

int64_t ClockPacer::basePts() const noexcept { return base_pts_; }

ClockPacer::PacingDecision ClockPacer::evaluate(
    int64_t pts_ms, std::chrono::steady_clock::time_point now) noexcept {
  if (!is_started_) {
    is_started_ = true;
    base_pts_ = pts_ms;
    base_wall_time_ = now;
    return {0, false};
  }

  int64_t elapsed_pts_ms = pts_ms - base_pts_;
  auto target_wall_time = base_wall_time_ + std::chrono::milliseconds(elapsed_pts_ms);
  auto diff_ms =
      std::chrono::duration_cast<std::chrono::milliseconds>(target_wall_time - now).count();

  // Check for discontinuity: if PTS drifted by more than discontinuity threshold forward or
  // backward
  if (diff_ms < -discontinuity_threshold_ms_ || diff_ms > discontinuity_threshold_ms_) {
    reset();
    return {0, true};
  }

  int64_t wait_ms = 0;
  if (diff_ms > 0) {
    wait_ms = std::min<int64_t>(diff_ms, max_wait_ms_);
  }

  return {wait_ms, false};
}

ClockPacer::PacingDecision ClockPacer::evaluateAudioMaster(int64_t video_pts_ms,
                                                           int64_t audio_pts_ms) noexcept {
  int64_t diff = video_pts_ms - audio_pts_ms;

  if (std::abs(diff) > discontinuity_threshold_ms_) {
    return {0, true};
  }

  // Deadband: within +/- 20ms (1 frame duration), maintain smooth cadence
  if (std::abs(diff) <= 20) {
    return {0, false};
  }

  if (diff > 0) {
    int64_t wait_ms = std::min<int64_t>(diff, max_wait_ms_);
    return {wait_ms, false};
  }

  return {0, false};
}

bool ClockPacer::wait(int64_t wait_ms, const std::atomic<bool>& stop_flag) const noexcept {
  if (stop_flag.load(std::memory_order_acquire)) {
    return false;
  }
  if (wait_ms <= 0) {
    return true;
  }

  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(wait_ms);

  while (std::chrono::steady_clock::now() < deadline) {
    if (stop_flag.load(std::memory_order_acquire)) {
      return false;
    }

    auto remaining_us = std::chrono::duration_cast<std::chrono::microseconds>(
                            deadline - std::chrono::steady_clock::now())
                            .count();

    if (remaining_us <= 200) {
      break;
    }

    if (remaining_us > 3000) {
      std::this_thread::sleep_for(std::chrono::microseconds(remaining_us - 1500));
    } else {
      std::this_thread::yield();
    }
  }

  return !stop_flag.load(std::memory_order_acquire);
}

}  // namespace iptv::renderer
