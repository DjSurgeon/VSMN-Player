#pragma once

#include <memory>

#include "iptv/renderer/i_audio_renderer.hpp"

namespace iptv::renderer {

/**
 * @brief SDL2-based Audio Renderer implementing IAudioRenderer with RAII lifecycle.
 *
 * Encapsulates SDL_AudioDeviceID and SDL subsystem refcounting using Pimpl idiom.
 * Fully move-only, preventing any accidental audio device duplication.
 */
class SdlAudioRenderer : public IAudioRenderer {
 public:
  explicit SdlAudioRenderer(int sample_rate = 48000, int channels = 2);
  ~SdlAudioRenderer() override;

  SdlAudioRenderer(const SdlAudioRenderer&) = delete;
  SdlAudioRenderer& operator=(const SdlAudioRenderer&) = delete;

  SdlAudioRenderer(SdlAudioRenderer&&) noexcept;
  SdlAudioRenderer& operator=(SdlAudioRenderer&&) noexcept;

  void initialize(int sample_rate, int channels) override;
  void render(decoder::DecodedFrame frame) override;
  void play() override;
  void pause() override;
  void stop() override;
  AudioRendererStats getAudioStats() const override;

  bool isDeviceOpen() const noexcept;
  int sampleRate() const noexcept;
  int channels() const noexcept;

 private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace iptv::renderer
