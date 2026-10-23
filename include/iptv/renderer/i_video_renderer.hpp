/**
 * @file i_video_renderer.hpp
 * @brief Pure virtual interface for video rendering providing API-agnostic
 *        support for initializing and rendering decoded video frames.
 */
#pragma once

#include "iptv/decoder/decoded_frame.hpp"
#include "iptv/renderer/renderer_types.hpp"

namespace iptv::renderer {

/**
 * @class IVideoRenderer
 * @brief Pure virtual interface for video rendering.
 * @details Graphics/audio API-agnostic interface that handles video frame rendering.
 *         Implementations are responsible for converting decoded frames to the
 *         target graphics subsystem's native format.
 */
class IVideoRenderer {
 public:
  IVideoRenderer() = default;
  virtual ~IVideoRenderer() = default;

  IVideoRenderer(const IVideoRenderer&) = delete;
  IVideoRenderer& operator=(const IVideoRenderer&) = delete;
  IVideoRenderer(IVideoRenderer&&) = default;
  IVideoRenderer& operator=(IVideoRenderer&&) = default;

  /**
   * @brief Initialize the video renderer with target resolution and framerate.
   * @param[in] width Width of the video frame in pixels.
   * @param[in] height Height of the video frame in pixels.
   * @param[in] framerate Target frame rate in frames per second.
   * @throws std::runtime_error If the renderer cannot be initialized with the
   *         specified parameters.
   * @note Implementations must handle resource allocation and setup for the
   *       target graphics subsystem.
   */
  virtual void initialize(int width, int height, double framerate) = 0;

  /**
   * @brief Render a decoded video frame.
   * @param[in] frame Decoded frame to render, consumed by move for zero-copy semantics.
   * @note The frame is consumed via move semantics; after this call the frame's
   *       data has been transferred to the renderer and the caller must not access
   *       the moved-from frame.
   * @throws std::runtime_error If rendering fails.
   */
  virtual void render(decoder::DecodedFrame frame) = 0;

  /**
   * @brief Retrieve rendering statistics collected since initialization.
   * @return VideoRendererStats containing frames_rendered, frames_dropped,
   *     and current_fps.
   * @throws std::runtime_error If statistics cannot be retrieved.
   * @note Statistics include total frames rendered, frames dropped due to
   *       timing issues, and the current FPS rate.
   */
  virtual VideoRendererStats getVideoStats() const = 0;

  /**
   * @brief Checks if the renderer window has requested to close.
   * @return true if close requested, false otherwise.
   */
  virtual bool shouldClose() const noexcept { return false; }
};

}  // namespace iptv::renderer
