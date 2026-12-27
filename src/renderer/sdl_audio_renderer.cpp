#include "iptv/renderer/sdl_audio_renderer.hpp"

#include <SDL2/SDL.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#include "iptv/renderer/audio_ring_buffer.hpp"

namespace iptv::renderer {

static std::atomic<int> s_sdl_audio_ref_count{0};
static std::mutex s_sdl_audio_mutex;

class SdlAudioRenderer::Impl {
 public:
  SDL_AudioDeviceID device_id{0};
  SDL_AudioSpec obtained_spec{};
  std::unique_ptr<AudioRingBuffer> ring_buffer;
  std::atomic<bool> is_playing{false};
  std::atomic<float> volume{1.0f};
  std::atomic<uint64_t> samples_played{0};
  std::atomic<uint64_t> buffer_underruns{0};
  std::atomic<uint64_t> frames_rendered{0};
  std::atomic<int64_t> base_pts_ms{-1};
  std::atomic<uint64_t> base_samples_played{0};
  std::atomic<int64_t> last_callback_pts_ms{-1};
  std::atomic<uint64_t> last_callback_steady_ns{0};
  int requested_sample_rate{48000};
  int requested_channels{2};

  Impl() = default;
  ~Impl();

  void openDevice(int sample_rate, int channels);
  void closeDevice() noexcept;

  static void audioCallback(void* userdata, Uint8* stream, int len);
};

void SdlAudioRenderer::Impl::audioCallback(void* userdata, Uint8* stream, int len) {
  if (userdata == nullptr || stream == nullptr || len <= 0) {
    return;
  }

  auto* impl = static_cast<Impl*>(userdata);
  if (!impl->ring_buffer) {
    std::fill_n(stream, len, 0);
    return;
  }

  auto result = impl->ring_buffer->read(std::span<uint8_t>{stream, static_cast<size_t>(len)});
  SdlAudioRenderer::applyVolumeS16(std::span<int16_t>{reinterpret_cast<int16_t*>(stream),
                                                      static_cast<size_t>(len) / sizeof(int16_t)},
                                   impl->volume.load(std::memory_order_relaxed));

  const int channels = impl->obtained_spec.channels > 0 ? impl->obtained_spec.channels : 2;
  const size_t bytes_per_frame = static_cast<size_t>(channels) * sizeof(int16_t);
  if (bytes_per_frame > 0 && result.elements_read > 0) {
    impl->samples_played.fetch_add(result.elements_read / bytes_per_frame,
                                   std::memory_order_relaxed);
  }

  if (result.had_underrun && impl->is_playing.load(std::memory_order_relaxed)) {
    impl->buffer_underruns.fetch_add(1, std::memory_order_relaxed);
  }

  int64_t base_pts = impl->base_pts_ms.load(std::memory_order_acquire);
  if (base_pts >= 0) {
    int freq = impl->obtained_spec.freq > 0 ? impl->obtained_spec.freq : 48000;
    uint64_t current_samples = impl->samples_played.load(std::memory_order_acquire);
    uint64_t base_samples = impl->base_samples_played.load(std::memory_order_relaxed);
    uint64_t played_since_base =
        current_samples >= base_samples ? (current_samples - base_samples) : 0;
    int64_t current_pts = base_pts + static_cast<int64_t>((played_since_base * 1000) / freq);

    impl->last_callback_pts_ms.store(current_pts, std::memory_order_release);

    auto now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                      std::chrono::steady_clock::now().time_since_epoch())
                      .count();
    impl->last_callback_steady_ns.store(now_ns, std::memory_order_release);
  }
}

void SdlAudioRenderer::Impl::closeDevice() noexcept {
  if (device_id != 0) {
    SDL_PauseAudioDevice(device_id, 1);
    SDL_CloseAudioDevice(device_id);
    device_id = 0;
    is_playing.store(false, std::memory_order_relaxed);
  }
  if (ring_buffer) {
    ring_buffer->abort();
    ring_buffer->clear();
  }
  base_pts_ms.store(-1, std::memory_order_relaxed);
  base_samples_played.store(0, std::memory_order_relaxed);
}

SdlAudioRenderer::Impl::~Impl() {
  closeDevice();
  std::lock_guard<std::mutex> lock{s_sdl_audio_mutex};
  if (s_sdl_audio_ref_count > 0) {
    s_sdl_audio_ref_count--;
    if (s_sdl_audio_ref_count == 0) {
      SDL_QuitSubSystem(SDL_INIT_AUDIO);
      if (SDL_WasInit(0) == 0) {
        SDL_Quit();
      }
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

  const size_t bytes_per_frame = static_cast<size_t>(channels > 0 ? channels : 2) * sizeof(int16_t);
  const size_t buffer_capacity_bytes =
      static_cast<size_t>(sample_rate > 0 ? sample_rate : 48000) * 8 * bytes_per_frame;
  ring_buffer = std::make_unique<AudioRingBuffer>(buffer_capacity_bytes, bytes_per_frame);

  SDL_AudioSpec desired{};
  desired.freq = sample_rate;
  desired.format = AUDIO_S16SYS;
  desired.channels = static_cast<Uint8>(channels);
  desired.samples = 2048;
  desired.callback = audioCallback;
  desired.userdata = this;

  device_id = SDL_OpenAudioDevice(nullptr, 0, &desired, &obtained_spec, 0);
  if (device_id == 0) {
    std::lock_guard<std::mutex> lock{s_sdl_audio_mutex};
    s_sdl_audio_ref_count--;
    if (s_sdl_audio_ref_count == 0) {
      SDL_QuitSubSystem(SDL_INIT_AUDIO);
      if (SDL_WasInit(0) == 0) {
        SDL_Quit();
      }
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
  if (!impl_ || impl_->device_id == 0 || !impl_->ring_buffer) {
    return;
  }

  if (frame.media_type != decoder::MediaType::Audio || frame.data.empty()) {
    return;
  }

  if (impl_->base_pts_ms.load(std::memory_order_relaxed) < 0 && frame.pts >= 0) {
    impl_->base_pts_ms.store(frame.pts / 1000, std::memory_order_release);
    impl_->base_samples_played.store(impl_->samples_played.load(std::memory_order_relaxed),
                                     std::memory_order_release);
  }
  while (impl_->is_playing.load(std::memory_order_relaxed) && !impl_->ring_buffer->isAborted() &&
         impl_->ring_buffer->availableSpace() < frame.data.size()) {
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  if (impl_->ring_buffer->isAborted()) {
    return;
  }
  const uint64_t dropped_before = impl_->ring_buffer->droppedBytes();
  impl_->ring_buffer->write(std::span<const uint8_t>{frame.data});
  const uint64_t dropped_delta = impl_->ring_buffer->droppedBytes() - dropped_before;
  if (dropped_delta > 0) {
    const int freq = impl_->obtained_spec.freq > 0 ? impl_->obtained_spec.freq : 48000;
    const size_t bpf = impl_->ring_buffer->frameAlignment();
    if (bpf > 0) {
      const int64_t dropped_ms =
          static_cast<int64_t>((dropped_delta / bpf) * 1000ULL / static_cast<uint64_t>(freq));
      if (dropped_ms > 0 && impl_->base_pts_ms.load(std::memory_order_relaxed) >= 0) {
        impl_->base_pts_ms.fetch_add(dropped_ms, std::memory_order_acq_rel);
      }
    }
  }
  impl_->frames_rendered.fetch_add(1, std::memory_order_relaxed);
}

void SdlAudioRenderer::play() {
  if (impl_ && impl_->device_id != 0) {
    SDL_PauseAudioDevice(impl_->device_id, 0);
    impl_->is_playing.store(true, std::memory_order_relaxed);
  }
}

void SdlAudioRenderer::pause() {
  if (impl_ && impl_->device_id != 0) {
    SDL_PauseAudioDevice(impl_->device_id, 1);
    impl_->is_playing.store(false, std::memory_order_relaxed);
  }
}

void SdlAudioRenderer::stop() {
  if (impl_ && impl_->device_id != 0) {
    SDL_PauseAudioDevice(impl_->device_id, 1);
    if (impl_->ring_buffer) {
      impl_->ring_buffer->abort();
      impl_->ring_buffer->clear();
    }
    impl_->base_pts_ms.store(-1, std::memory_order_relaxed);
    impl_->base_samples_played.store(0, std::memory_order_relaxed);
    impl_->is_playing.store(false, std::memory_order_relaxed);
  }
}

AudioRendererStats SdlAudioRenderer::getAudioStats() const {
  if (!impl_) {
    return {};
  }

  AudioRendererStats s{};
  s.samples_played = impl_->samples_played.load(std::memory_order_relaxed);
  s.buffer_underruns = impl_->buffer_underruns.load(std::memory_order_relaxed);
  if (impl_->ring_buffer) {
    s.dropped_bytes = impl_->ring_buffer->droppedBytes();
  }
  return s;
}

bool SdlAudioRenderer::isDeviceOpen() const noexcept { return impl_ && impl_->device_id != 0; }

int SdlAudioRenderer::sampleRate() const noexcept { return impl_ ? impl_->obtained_spec.freq : 0; }

int64_t SdlAudioRenderer::getCurrentAudioPtsMs() const noexcept {
  if (!impl_ || impl_->device_id == 0) {
    return -1;
  }
  int64_t pts = impl_->last_callback_pts_ms.load(std::memory_order_acquire);
  if (pts < 0) {
    return -1;
  }
  uint64_t t0 = impl_->last_callback_steady_ns.load(std::memory_order_acquire);
  uint64_t now = std::chrono::duration_cast<std::chrono::nanoseconds>(
                     std::chrono::steady_clock::now().time_since_epoch())
                     .count();
  int64_t elapsed_ms = (now > t0) ? static_cast<int64_t>((now - t0) / 1000000) : 0;
  elapsed_ms = std::min<int64_t>(elapsed_ms, 100);
  int freq = impl_->obtained_spec.freq > 0 ? impl_->obtained_spec.freq : 48000;
  int64_t dma_delay_ms = (2048 * 1000) / freq;
  return pts + elapsed_ms - dma_delay_ms;
}

void SdlAudioRenderer::resetAudioClock(int64_t new_base_pts_ms) noexcept {
  if (impl_) {
    impl_->base_pts_ms.store(new_base_pts_ms, std::memory_order_release);
    impl_->base_samples_played.store(impl_->samples_played.load(std::memory_order_acquire),
                                     std::memory_order_release);
    if (impl_->ring_buffer) {
      impl_->ring_buffer->clear();
    }
  }
}

int SdlAudioRenderer::channels() const noexcept {
  return impl_ ? impl_->obtained_spec.channels : 0;
}

void SdlAudioRenderer::setVolume(float v) noexcept {
  const float clamped = std::isnan(v) ? 0.0f : std::clamp(v, 0.0f, 1.0f);
  if (impl_)
    impl_->volume.store(clamped, std::memory_order_relaxed);
}
float SdlAudioRenderer::volume() const noexcept {
  return impl_ ? impl_->volume.load(std::memory_order_relaxed) : 1.0f;
}
void SdlAudioRenderer::applyVolumeS16(std::span<int16_t> samples, float v) noexcept {
  const float gain = std::isnan(v) ? 0.0f : std::clamp(v, 0.0f, 1.0f);
  if (gain >= 1.0f)
    return;
  if (gain <= 0.0f) {
    std::fill(samples.begin(), samples.end(), int16_t{0});
    return;
  }
  for (int16_t& s : samples) {
    const long scaled = std::lround(static_cast<double>(s) * static_cast<double>(gain));
    s = static_cast<int16_t>(std::clamp<long>(scaled, -32768L, 32767L));
  }
}
}  // namespace iptv::renderer
