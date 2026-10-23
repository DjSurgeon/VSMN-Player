#pragma once

/**
 * @file sdl_audio_renderer.hpp
 * @brief SDL2-based Audio Renderer implementing IAudioRenderer with RAII lifecycle.
 *
 * Encapsulates SDL_AudioDeviceID and SDL subsystem refcounting using Pimpl idiom.
 * Fully move-only, preventing any accidental audio device duplication.
 */
#include <chrono>
#include <memory>

#include "iptv/renderer/i_audio_renderer.hpp"

namespace iptv::renderer {

/**
 * @class SdlAudioRenderer
 * @brief SDL2-based Audio Renderer implementing IAudioRenderer with RAII lifecycle.
 *
 * Encapsulates SDL_AudioDeviceID and SDL subsystem refcounting using Pimpl idiom.
 * Fully move-only, preventing any accidental audio device duplication.
 * @details This class manages the lifecycle of an SDL audio device through RAII,
 *           providing a C++ wrapper around SDL's audio rendering capabilities. It is
 *           designed to be fully move-only to prevent accidental device duplication,
 *           and uses the Pimpl idiom to hide implementation details such as
 *           SDL_AudioDeviceID management and subsystem refcounting.
 */
class SdlAudioRenderer : public IAudioRenderer {
 public:
  /**
   * @brief Constructs an SdlAudioRenderer with the given sample rate and channel count.
   * @param[in] sample_rate The audio sample rate in Hz. Defaults to 48000.
   * @param[in] channels The number of audio channels. Defaults to 2.
   */
  explicit SdlAudioRenderer(int sample_rate = 48000, int channels = 2);

  /**
   * @brief Destructs the renderer, releasing the SDL audio device.
   */
  ~SdlAudioRenderer() override;

  /**
   * @brief Copy constructor is deleted to prevent audio device duplication.
   * @note Copying SdlAudioRenderer is not allowed.
   */
  SdlAudioRenderer(const SdlAudioRenderer&) = delete;

  /**
   * @brief Copy assignment operator is deleted to prevent audio device duplication.
   * @note Copy-assigning SdlAudioRenderer is not allowed.
   */
  SdlAudioRenderer& operator=(const SdlAudioRenderer&) = delete;

  /**
   * @brief Move constructor. Takes ownership of the SDL audio device from another renderer.
   * @note Move-constructed renderer assumes ownership of the SDL audio device.
   */
  SdlAudioRenderer(SdlAudioRenderer&&) noexcept;

  /**
   * @brief Move assignment operator. Takes ownership of the SDL audio device.
   * @note Move-assigns the SDL audio device ownership.
   */
  SdlAudioRenderer& operator=(SdlAudioRenderer&&) noexcept;

  /**
   * @brief Reinitializes the audio device with new parameters.
   * @param[in] sample_rate New sample rate in Hz.
   * @param[in] channels New channel count.
   */
  void initialize(int sample_rate, int channels) override;

  /**
   * @brief Render a decoded audio frame.
   * @param[in] frame The decoded audio frame to render.
   */
  void render(decoder::DecodedFrame frame) override;

  /**
   * @brief Starts or resumes audio playback.
   */
  void play() override;

  /**
   * @brief Pauses audio playback.
   */
  void pause() override;

  /**
   * @brief Stops audio playback and releases resources.
   */
  void stop() override;

  /**
   * @brief Retrieves current audio renderer statistics.
   * @return AudioRendererStats Struct containing audio statistics.
   * @note This function is thread-safe.
   */
  AudioRendererStats getAudioStats() const override;
  int64_t getCurrentAudioPtsMs() const noexcept override;
  void resetAudioClock(int64_t new_base_pts_ms) noexcept override;

  /**
   * @brief Checks if the audio device is currently open.
   * @return `true` if the device is open, `false` otherwise.
   * @note `Noexcept` specifier: `true`.
   */
  bool isDeviceOpen() const noexcept;

  /**
   * @brief Returns the current audio sample rate.
   * @return Sample rate in Hz.
   * @note `Noexcept` specifier: `true`.
   */
  int sampleRate() const noexcept;

  /**
   * @brief Returns the current number of audio channels.
   * @return Channel count.
   * @note `Noexcept` specifier: `true`.
   */
  int channels() const noexcept;

 private:
  /**
   * @brief Pimpl implementation detail for SdlAudioRenderer.
   */
  class Impl;

  /**
   * @brief Pointer to the implementation object using the Pimpl idiom.
   */
  std::unique_ptr<Impl> impl_;
};

}  // namespace iptv::renderer
