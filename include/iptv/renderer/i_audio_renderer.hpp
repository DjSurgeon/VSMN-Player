#pragma once

#include "iptv/decoder/decoded_frame.hpp"
#include "iptv/renderer/renderer_types.hpp"

namespace iptv::renderer {

/**
 * @brief Pure virtual interface for audio rendering.
 *
 * Audio/audio API-agnostic interface that handles audio frame playback.
 * Implementations are responsible for converting decoded audio frames to
 * the target audio subsystem's native format.
 */
class IAudioRenderer {
 public:
  IAudioRenderer() = default;
  virtual ~IAudioRenderer() = default;

  IAudioRenderer(const IAudioRenderer&) = delete;
  IAudioRenderer& operator=(const IAudioRenderer&) = delete;
  IAudioRenderer(IAudioRenderer&&) = default;
  IAudioRenderer& operator=(IAudioRenderer&&) = default;

  /**
   * @brief Initialize the audio renderer with target sample rate and channel count.
   * @param sample_rate Target sample rate in Hz.
   * @param channels Target channel count.
   */
  virtual void initialize(int sample_rate, int channels) = 0;

  /**
   * @brief Render a decoded audio frame for playback.
   * @param frame Decoded frame to render, consumed by move for zero-copy semantics.
   *
   * The frame is consumed via move semantics; after this call the frame's
   * data has been transferred to the renderer and the caller must not access
   * the moved-from frame.
   */
  virtual void render(decoder::DecodedFrame frame) = 0;

  /**
   * @brief Start or resume audio playback.
   */
  virtual void play() = 0;

  /**
   * @brief Pause audio playback.
   */
  virtual void pause() = 0;

  /**
   * @brief Stop audio playback and reset position to the beginning.
   */
  virtual void stop() = 0;

  /**
   * @brief Retrieve audio rendering statistics collected since initialization.
   * @return AudioRendererStats containing samples_played and buffer_underruns.
   */
  virtual AudioRendererStats getAudioStats() const = 0;
};

}  // namespace iptv::renderer