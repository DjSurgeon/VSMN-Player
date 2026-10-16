#pragma once

#include "iptv/decoder/decoded_frame.hpp"
#include "iptv/renderer/renderer_types.hpp"

namespace iptv::renderer {

/**
 * @brief Pure virtual interface for video rendering.
 *
 * Graphics/audio API-agnostic interface that handles video frame rendering.
 * Implementations are responsible for converting decoded frames to the
 * target graphics subsystem's native format.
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
   * @param width Width of the video frame in pixels.
   * @param height Height of the video frame in pixels.
   * @param framerate Target frame rate in frames per second.
   */
  virtual void initialize(int width, int height, double framerate) = 0;

  /**
   * @brief Render a decoded video frame.
   * @param frame Decoded frame to render, consumed by move for zero-copy semantics.
   *
   * The frame is consumed via move semantics; after this call the frame's
   * data has been transferred to the renderer and the caller must not access
   * the moved-from frame.
   */
  virtual void render(decoder::DecodedFrame frame) = 0;

  /**
   * @brief Retrieve rendering statistics collected since initialization.
   * @return VideoRendererStats containing frames_rendered, frames_dropped,
   *     and current_fps.
   */
  virtual VideoRendererStats getVideoStats() const = 0;
};

}  // namespace iptv::renderer