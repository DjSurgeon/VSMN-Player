#include "iptv/renderer/sdl_audio_renderer.hpp"

#include <SDL2/SDL.h>

#include <atomic>
#include <mutex>
#include <stdexcept>
#include <string>
#include <utility>

namespace iptv::renderer {

static std::atomic<int> s_sdl_audio_ref_count{0};
static std::mutex s_sdl_audio_mutex;

class SdlAudioRenderer::Impl {
 public:
  SDL_AudioDeviceID device_id{0};
  SDL_AudioSpec obtained_spec{};
  AudioRendererStats stats{};
  bool is_playing{false};
  int requested_sample_rate{48000};
  int requested_channels{2};

  Impl() = default;
  ~Impl();

  void openDevice(int sample_rate, int channels);
  void closeDevice() noexcept;
};

void SdlAudioRenderer::Impl::closeDevice() noexcept {
  if (device_id != 0) {
    SDL_CloseAudioDevice(device_id);
    device_id = 0;
    is_playing = false;
  }
}

SdlAudioRenderer::Impl::~Impl() {
  closeDevice();
  std::lock_guard<std::mutex> lock{s_sdl_audio_mutex};
  if (s_sdl_audio_ref_count > 0) {
    s_sdl_audio_ref_count--;
    if (s_sdl_audio_ref_count == 0) {
      SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
  }
}

void SdlAudioRenderer::Impl::openDevice(int sample_rate, int channels) {
  closeDevice();

  {
    std::lock_guard<std::mutex> lock{s_sdl_audio_mutex};
    if (s_sdl_audio_ref_count == 0) {
      if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) {
        throw std::runtime_error(std::string("Failed to initialize SDL audio: ") + SDL_GetError());
      }
    }
    s_sdl_audio_ref_count++;
  }

  requested_sample_rate = sample_rate;
  requested_channels = channels;

  SDL_AudioSpec desired{};
  desired.freq = sample_rate;
  desired.format = AUDIO_S16SYS;
  desired.channels = static_cast<Uint8>(channels);
  desired.samples = 2048;
  desired.callback = nullptr;

  device_id = SDL_OpenAudioDevice(nullptr, 0, &desired, &obtained_spec, 0);
  if (device_id == 0) {
    std::lock_guard<std::mutex> lock{s_sdl_audio_mutex};
    s_sdl_audio_ref_count--;
    if (s_sdl_audio_ref_count == 0) {
      SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
    throw std::runtime_error(std::string("Failed to open SDL audio device: ") + SDL_GetError());
  }
}

SdlAudioRenderer::SdlAudioRenderer(int sample_rate, int channels)
    : impl_(std::make_unique<Impl>()) {
  impl_->openDevice(sample_rate, channels);
}

SdlAudioRenderer::~SdlAudioRenderer() = default;

SdlAudioRenderer::SdlAudioRenderer(SdlAudioRenderer&&) noexcept = default;
SdlAudioRenderer& SdlAudioRenderer::operator=(SdlAudioRenderer&&) noexcept = default;

void SdlAudioRenderer::initialize(int sample_rate, int channels) {
  if (impl_) {
    impl_->openDevice(sample_rate, channels);
  }
}

void SdlAudioRenderer::render(decoder::DecodedFrame frame) {
  (void)frame;
}

void SdlAudioRenderer::play() {
  if (impl_ && impl_->device_id != 0) {
    SDL_PauseAudioDevice(impl_->device_id, 0);
    impl_->is_playing = true;
  }
}

void SdlAudioRenderer::pause() {
  if (impl_ && impl_->device_id != 0) {
    SDL_PauseAudioDevice(impl_->device_id, 1);
    impl_->is_playing = false;
  }
}

void SdlAudioRenderer::stop() {
  if (impl_ && impl_->device_id != 0) {
    SDL_PauseAudioDevice(impl_->device_id, 1);
    SDL_ClearQueuedAudio(impl_->device_id);
    impl_->is_playing = false;
  }
}

AudioRendererStats SdlAudioRenderer::getAudioStats() const {
  if (impl_) {
    return impl_->stats;
  }
  return {};
}

bool SdlAudioRenderer::isDeviceOpen() const noexcept {
  return impl_ && impl_->device_id != 0;
}

int SdlAudioRenderer::sampleRate() const noexcept {
  return impl_ ? impl_->obtained_spec.freq : 0;
}

int SdlAudioRenderer::channels() const noexcept {
  return impl_ ? impl_->obtained_spec.channels : 0;
}

}  // namespace iptv::renderer