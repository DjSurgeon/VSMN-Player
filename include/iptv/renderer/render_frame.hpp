#pragma once

#include <cstdint>
#include <vector>

#include "iptv/renderer/renderer_types.hpp"

namespace iptv::renderer {

/**
 * @brief Rendered video frame with GPU texture reference and timing.
 *
 * Represents a single video frame ready for presentation. Move-only:
 * copying is deleted to enforce zero-copy semantics across the rendering
 * pipeline. The texture_id is an opaque GPU handle (e.g. OpenGL GLuint)
 * that must not be dereferenced or duplicated without explicit API context.
 */
struct RenderFrame {
  /// Opaque GPU handle (e.g. OpenGL GLuint).
  uint32_t texture_id{0};
  /// Pixel format of the frame.
  TextureFormat format{TextureFormat::YUV420P};
  /// Frame width in pixels.
  int width{0};
  /// Frame height in pixels.
  int height{0};
  /// Presentation time stamp in microseconds.
  int64_t pts_us{0};
  /// Deadline for presentation in microseconds.
  /// Frames presented after this deadline may be dropped to maintain
  /// A/V sync - deadline for presentation in microseconds.
  int64_t presentation_deadline_us{0};

  RenderFrame() = default;
  RenderFrame(const RenderFrame&) = delete;
  RenderFrame& operator=(const RenderFrame&) = delete;
  RenderFrame(RenderFrame&& other) noexcept {
    texture_id = other.texture_id;
    format = other.format;
    width = other.width;
    height = other.height;
    pts_us = other.pts_us;
    presentation_deadline_us = other.presentation_deadline_us;
    other.texture_id = 0;
    other.width = 0;
    other.height = 0;
    other.pts_us = 0;
    other.presentation_deadline_us = 0;
  }
  RenderFrame& operator=(RenderFrame&& other) noexcept {
    if (this != &other) {
      texture_id = other.texture_id;
      format = other.format;
      width = other.width;
      height = other.height;
      pts_us = other.pts_us;
      presentation_deadline_us = other.presentation_deadline_us;
      other.texture_id = 0;
      other.width = 0;
      other.height = 0;
      other.pts_us = 0;
      other.presentation_deadline_us = 0;
    }
    return *this;
  }
};

/**
 * @brief Rendered audio frame with buffer and timing.
 *
 * Represents a contiguous block of audio samples ready for playback.
 * Move-only: copying is deleted to enforce zero-copy buffer transfer.
 * The audio_buffer payload is transferred on move without allocation
 * when the source vector's capacity is consumed.
 */
struct AudioRenderFrame {
  /// Audio sample buffer containing interleaved planar data.
  std::vector<uint8_t> audio_buffer;
  /// Sample rate in Hertz.
  int sample_rate{0};
  /// Channel count (e.g. 1 for mono, 2 for stereo).
  int channels{0};
  /// Presentation time stamp in microseconds.
  int64_t pts_us{0};
  /// Number of samples contained in audio_buffer.
  std::size_t samples_count{0};

  AudioRenderFrame() = default;
  AudioRenderFrame(const AudioRenderFrame&) = delete;
  AudioRenderFrame& operator=(const AudioRenderFrame&) = delete;
  AudioRenderFrame(AudioRenderFrame&& other) noexcept {
    audio_buffer = std::move(other.audio_buffer);
    sample_rate = other.sample_rate;
    channels = other.channels;
    pts_us = other.pts_us;
    samples_count = other.samples_count;
    other.sample_rate = 0;
    other.channels = 0;
    other.pts_us = 0;
    other.samples_count = 0;
  }
  AudioRenderFrame& operator=(AudioRenderFrame&& other) noexcept {
    if (this != &other) {
      audio_buffer = std::move(other.audio_buffer);
      sample_rate = other.sample_rate;
      channels = other.channels;
      pts_us = other.pts_us;
      samples_count = other.samples_count;
      other.sample_rate = 0;
      other.channels = 0;
      other.pts_us = 0;
      other.samples_count = 0;
    }
    return *this;
  }
};

}  // namespace iptv::renderer