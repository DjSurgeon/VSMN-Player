#pragma once

#include <cstdint>

namespace iptv::renderer {

/**
 * @brief Video renderer statistics collected during rendering.
 *
 * Tracked metrics for video frame rendering performance and frame handling.
 */
struct VideoRendererStats {
  /// Total number of frames successfully rendered.
  uint64_t frames_rendered{0};
  /// Total number of frames dropped (not presented).
  uint64_t frames_dropped{0};
  /// Current frame rate estimate in frames per second.
  double current_fps{0.0};
};

/**
 * @brief Audio renderer statistics collected during rendering.
 *
 * Tracked metrics for audio playback performance and buffer health.
 */
struct AudioRendererStats {
  /// Total number of audio samples played.
  uint64_t samples_played{0};
  /// Total number of buffer underruns experienced during playback.
  uint64_t buffer_underruns{0};
};

/**
 * @brief Video frame dimensions POD struct.
 *
 * Used by renderer interfaces to describe screen resolution and layout
 * without depending on graphics API-specific types.
 */
struct VideoDimensions {
  /// Width in pixels.
  int width{0};
  /// Height in pixels.
  int height{0};
};

/**
 * @brief Audio configuration POD struct.
 *
 * Used by renderer interfaces to describe audio playback parameters
 * without depending on audio API-specific types.
 */
struct AudioConfig {
  /// Sample rate in Hz.
  int sample_rate{0};
  /// Channel count.
  int channels{0};
};

}  // namespace iptv::renderer