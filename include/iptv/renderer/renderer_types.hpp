/**
 * @file renderer_types.hpp
 * @brief Header file containing renderer type definitions, statistics structures,
 * and utility functions for the IPTV rendering pipeline.
 */
#pragma once

#include <cstdint>

namespace iptv::renderer {

/**
 * @enum TextureFormat
 * @brief GPU-agnostic texture formats used across the rendering pipeline.
 * @details Maps to common Vulkan/DirectX/OpenGL formats without tying to any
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
  uint64_t dropped_bytes{0};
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

/**
 * @brief Viewport coordinates and dimensions for rendering.
 */
struct ViewportRect {
  int x{0};
  int y{0};
  int width{0};
  int height{0};
};

/**
 * @brief Pure helper to compute letterbox/pillarbox viewport preserving frame aspect ratio.
 *
 * @param [in] window_w  Width of the window in pixels.
 * @param [in] window_h  Height of the window in pixels.
 * @param [in] frame_w   Width of the frame in pixels.
 * @param [in] frame_h   Height of the frame in pixels.
 * @return ViewportRect  Computed viewport rectangle with letterbox/pillarbox bars.
 * @note Handles edge cases where dimensions are non-positive by returning a zero-sized
 *       viewport or clamped values. Uses floating-point aspect ratio comparison to decide
 *       between pillarbox and letterbox orientation.
 */
inline ViewportRect calculateLetterboxViewport(int window_w, int window_h, int frame_w,
                                               int frame_h) noexcept {
  if (window_w <= 0 || window_h <= 0 || frame_w <= 0 || frame_h <= 0) {
    return {0, 0, (window_w > 0 ? window_w : 0), (window_h > 0 ? window_h : 0)};
  }

  const double frame_aspect = static_cast<double>(frame_w) / static_cast<double>(frame_h);
  const double window_aspect = static_cast<double>(window_w) / static_cast<double>(window_h);

  if (window_aspect > frame_aspect) {
    // Window is wider than frame -> pillarbox (black bars on left & right)
    const int vp_w = static_cast<int>(static_cast<double>(window_h) * frame_aspect);
    const int vp_x = (window_w - vp_w) / 2;
    return {vp_x, 0, vp_w, window_h};
  } else {
    // Window is taller than frame -> letterbox (black bars on top & bottom)
    const int vp_h = static_cast<int>(static_cast<double>(window_w) / frame_aspect);
    const int vp_y = (window_h - vp_h) / 2;
    return {0, vp_y, window_w, vp_h};
  }
}

}  // namespace iptv::renderer
