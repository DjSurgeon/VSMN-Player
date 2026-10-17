#pragma once

#include <cstdint>

namespace iptv::renderer {

/**
 * @brief Texture format enumeration.
 *
 * GPU-agnostic texture formats used across the rendering pipeline.
 * Maps to common Vulkan/DirectX/OpenGL formats without tying to any
 * specific API.
 */
enum class TextureFormat : uint8_t {
  /// YUV 4:2:0 planar format (common for video decoding).
  YUV420P,
  /// RGBA 32-bit format.
  RGBA32,
  /// Depth-stencil combined format.
  Depth24Stencil8,
};

/**
 * @brief Overall renderer statistics collected during rendering.
 *
 * Combines video and audio rendering metrics into a single stats
 * struct for holistic performance tracking.
 */
struct RendererStats {
  /// Total number of frames successfully rendered.
  uint64_t frames_rendered{0};
  /// Total number of frames dropped (not presented).
  uint64_t frames_dropped{0};
  /// Total number of audio samples played.
  uint64_t audio_samples_played{0};
  /// Total number of buffer underruns experienced during playback.
  uint64_t audio_underruns{0};
  /// Average latency in milliseconds across all rendered frames.
  double average_latency_ms{0.0};
  /// Audio-to-video synchronization error in microseconds.
  /// Positive means audio leads video, negative means video leads audio.
  int64_t sync_error_us{0};
};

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