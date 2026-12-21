#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace iptv::gui {

/** @brief High-level playback lifecycle states rendered by the GUI. */
enum class PlayerStatus {
  Idle,     ///< No stream loaded.
  Loading,  ///< Connecting and buffering initial segments.
  Playing,  ///< Active audio/video playback.
  Paused,   ///< Playback paused by user.
  Stopped,  ///< Playback explicitly stopped.
  Error,    ///< Unrecoverable stream or network error.
};

/**
 * @brief Validates whether transitioning from one PlayerStatus to another is legal.
 * @param from Current playback status.
 * @param to Target playback status.
 * @return True if the transition is permitted by the state machine.
 */
constexpr bool canTransition(PlayerStatus from, PlayerStatus to) noexcept {
  if (from == to || to == PlayerStatus::Error) {
    return true;
  }
  switch (from) {
    case PlayerStatus::Idle:
      return to == PlayerStatus::Loading;
    case PlayerStatus::Loading:
      return to == PlayerStatus::Playing || to == PlayerStatus::Stopped || to == PlayerStatus::Idle;
    case PlayerStatus::Playing:
      return to == PlayerStatus::Paused || to == PlayerStatus::Stopped ||
             to == PlayerStatus::Loading;
    case PlayerStatus::Paused:
      return to == PlayerStatus::Playing || to == PlayerStatus::Stopped ||
             to == PlayerStatus::Loading;
    case PlayerStatus::Stopped:
      return to == PlayerStatus::Loading || to == PlayerStatus::Idle;
    case PlayerStatus::Error:
      return to == PlayerStatus::Loading || to == PlayerStatus::Idle;
  }
  return false;
}

/** @brief Immutable per-frame playback telemetry snapshot consumed by the GUI. */
struct PlayerState {
  PlayerStatus status{PlayerStatus::Idle};      ///< Current playback lifecycle state.
  std::optional<size_t> current_channel_index;  ///< Active channel index, if any.
  float volume{1.0f};                           ///< Audio volume in [0.0, 1.0].
  double fps{0.0};                              ///< Measured rendering frame rate.
  int64_t sync_error_ms{0};                     ///< Audio-video sync error in milliseconds.
  uint64_t underruns{0};                        ///< Cumulative audio buffer underruns.
  uint64_t dropped_bytes{0};                    ///< Cumulative dropped audio bytes.
  uint32_t bitrate_kbps{0};                     ///< Active stream bitrate in kbps.
  std::string active_video_codec;               ///< Active video codec name.
  std::string active_audio_codec;               ///< Active audio codec name.
  std::optional<std::string> last_error;        ///< Last user-visible error message.
};

}  // namespace iptv::gui
