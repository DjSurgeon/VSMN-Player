/**
 * @file render_frame.hpp
 * @brief Header defining render frame structures for video and audio frames in the IPTV renderer.
 * @details This module provides move-only structs representing video and audio frames ready for
 * presentation, encapsulating GPU texture references, timing information, and audio sample buffers.
 */
#pragma once

#include <cstdint>
#include <vector>

#include "iptv/renderer/renderer_types.hpp"

namespace iptv::renderer {

/**
 * @struct RenderFrame
 * @brief Rendered video frame with GPU texture reference and timing.
 *
 * Represents a single video frame ready for presentation. Move-only:
 * copying is deleted to enforce zero-copy semantics across the rendering
 * pipeline. The texture_id is an opaque GPU handle (e.g. OpenGL GLuint)
 * that must not be dereferenced or duplicated without explicit API context.
 * @details This struct encapsulates the essential metadata and GPU resources
 *          required to render a single video frame. It is designed for move-only
 *          transfer across the rendering pipeline to maintain zero-copy semantics.
 *          Copy operations are explicitly deleted to prevent accidental duplication
 *          of GPU handles or buffer data.
 */
struct RenderFrame {
  /// @brief Opaque GPU handle (e.g. OpenGL GLuint).
  uint32_t texture_id{0};
  /// @brief Pixel format of the frame.
  TextureFormat format{TextureFormat::YUV420P};
  /// @brief Frame width in pixels.
  int width{0};
  /// @brief Frame height in pixels.
  int height{0};
  /// @brief Presentation time stamp in microseconds.
  int64_t pts_us{0};
  /// @brief Deadline for presentation in microseconds.
  /// Frames presented after this deadline may be dropped to maintain
  /// A/V sync - deadline for presentation in microseconds.
  int64_t presentation_deadline_us{0};

  /**
   * @brief Default constructor. Initializes a RenderFrame with default values.
   * @details Members are zero-initialized or set to default enum values.
   * @return None.
   * @throws No exceptions.
   * @note Default initialization sets all members to zero or default enum values.
   */
  RenderFrame() = default;
  /**
   * @brief Copy constructor. Deleted to enforce move-only semantics.
   * @param [in] other [in] Source RenderFrame (copy construction is deleted).
   * @return None.
   * @throws No exceptions.
   * @note Copy construction is deleted to enforce zero-copy semantics across the rendering
   * pipeline.
   */
  RenderFrame(const RenderFrame&) = delete;
  /**
   * @brief Copy assignment operator. Deleted to enforce move-only semantics.
   * @param [in] other [in] Source RenderFrame (copy assignment is deleted).
   * @return RenderFrame& Reference to this RenderFrame after assignment (not returned due to
   * deletion).
   * @throws No exceptions.
   * @note Copy assignment is deleted to prevent accidental duplication of GPU resources.
   */
  RenderFrame& operator=(const RenderFrame&) = delete;
  /**
   * @brief Move constructor. Transfers ownership of GPU resources and frame data from @p other.
   * @param [in] other [in] Source RenderFrame to move from. Must not be used after the move.
   * @return None.
   * @throws No exceptions thrown (noexcept).
   * @note Member variables of @p other are reset to default values after the move. The moved-from
   * object is in a valid but unspecified state.
   */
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
  /**
   * @brief Move assignment operator. Transfers ownership of GPU resources and frame data from @p
   * other.
   * @param [in] other [in] Source RenderFrame to move assign from. Self-assignment is checked.
   * @return RenderFrame& Reference to this RenderFrame after assignment.
   * @throws No exceptions thrown (noexcept).
   * @note Self-assignment is checked (@c this != &other) to avoid self-destruction. Member
   * variables of @p other are reset to default values.
   */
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
 * @struct AudioRenderFrame
 * @brief Rendered audio frame with buffer and timing.
 *
 * Represents a contiguous block of audio samples ready for playback.
 * Move-only: copying is deleted to enforce zero-copy buffer transfer.
 * The audio_buffer payload is transferred on move without allocation
 * when the source vector's capacity is consumed.
 * @details This struct encapsulates the audio sample buffer, timing metadata,
 *          and channel configuration required for audio playback. It is designed
 *          for move-only transfer across the audio rendering pipeline to maintain
 *          zero-copy buffer semantics. Copy operations are explicitly deleted.
 */
struct AudioRenderFrame {
  /// @brief Audio sample buffer containing interleaved planar data.
  std::vector<uint8_t> audio_buffer;
  /// @brief Sample rate in Hertz.
  int sample_rate{0};
  /// @brief Channel count (e.g. 1 for mono, 2 for stereo).
  int channels{0};
  /// @brief Presentation time stamp in microseconds.
  int64_t pts_us{0};
  /// @brief Number of samples contained in audio_buffer.
  std::size_t samples_count{0};

  /**
   * @brief Default constructor. Initializes an AudioRenderFrame with default values.
   * @details Members are zero-initialized or set to default values.
   * @return None.
   * @throws No exceptions.
   * @note Default initialization sets all members to zero or default values.
   */
  AudioRenderFrame() = default;
  /**
   * @brief Copy constructor. Deleted to enforce move-only semantics.
   * @param [in] other [in] Source AudioRenderFrame (copy construction is deleted).
   * @return None.
   * @throws No exceptions.
   * @note Copy construction is deleted to enforce zero-copy buffer transfer semantics.
   */
  AudioRenderFrame(const AudioRenderFrame&) = delete;
  /**
   * @brief Copy assignment operator. Deleted to enforce move-only semantics.
   * @param [in] other [in] Source AudioRenderFrame (copy assignment is deleted).
   * @return AudioRenderFrame& Reference to this AudioRenderFrame after assignment (not returned due
   * to deletion).
   * @throws No exceptions.
   * @note Copy assignment is deleted to prevent accidental duplication of audio buffer data.
   */
  AudioRenderFrame& operator=(const AudioRenderFrame&) = delete;
  /**
   * @brief Move constructor. Transfers ownership of audio buffer and frame data from @p other.
   * @param [in] other [in] Source AudioRenderFrame to move from. Must not be used after the move.
   * @return None.
   * @throws No exceptions thrown (noexcept).
   * @note Member variables of @p other are reset to default values after the move. The audio_buffer
   * is transferred without allocation when the source vector's capacity is consumed.
   */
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
  /**
   * @brief Move assignment operator. Transfers ownership of audio buffer and frame data from @p
   * other.
   * @param [in] other [in] Source AudioRenderFrame to move assign from. Self-assignment is checked.
   * @return AudioRenderFrame& Reference to this AudioRenderFrame after assignment.
   * @throws No exceptions thrown (noexcept).
   * @note Self-assignment is checked (@c this != &other) to avoid self-destruction. The
   * audio_buffer is transferred on move without allocation when the source vector's capacity is
   * consumed.
   */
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
