/**
 * @file i_audio_renderer.hpp
 * @brief Pure virtual interface for audio rendering.
 *
 * Audio/audio API-agnostic interface that handles audio frame playback.
 * Implementations are responsible for converting decoded audio frames to
 * the target audio subsystem's native format.
 */
#pragma once

#include "iptv/decoder/decoded_frame.hpp"
#include "iptv/renderer/renderer_types.hpp"

namespace iptv::renderer {

/**
 * @class IAudioRenderer
 * @brief Pure virtual interface for audio rendering.
 * @details Audio/audio API-agnostic interface that handles audio frame playback.
 * Implementations are responsible for converting decoded audio frames to
 * the target audio subsystem's native format.
 */
class IAudioRenderer {
 public:
  IAudioRenderer() = default;
  /**
   * @brief Default virtual destructor.
   */
  virtual ~IAudioRenderer() = default;

  IAudioRenderer(const IAudioRenderer&) = delete;
  /**
   * @brief Copy constructor is deleted.
   */
  IAudioRenderer& operator=(const IAudioRenderer&) = delete;
  IAudioRenderer(IAudioRenderer&&) = default;
  /**
   * @brief Move constructor is defaulted.
   */
  IAudioRenderer& operator=(IAudioRenderer&&) = default;

  /**
   * @brief Initialize the audio renderer with target sample rate and channel count.
   * @param [in] sample_rate Target sample rate in Hz.
   * @param [in] channels Target channel count.
   */
  virtual void initialize(int sample_rate, int channels) = 0;

  /**
   * @brief Render a decoded audio frame for playback.
   * @param [in] frame Decoded frame to render, consumed by move for zero-copy semantics.
   * @note The frame is consumed via move semantics; after this call the frame's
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

  /**
   * @brief Returns currently playing audio presentation timestamp in milliseconds.
   * @return PTS in ms, or -1 if no audio frames played yet.
   */
  virtual int64_t getCurrentAudioPtsMs() const noexcept { return -1; }
  virtual void resetAudioClock(int64_t) noexcept {}
};

}  // namespace iptv::renderer
