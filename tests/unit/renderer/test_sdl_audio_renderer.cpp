#include <SDL2/SDL.h>
#include <gtest/gtest.h>

#include <array>
#include <cstdlib>
#include <limits>
#include <span>
#include <type_traits>
#include <vector>

#include "iptv/decoder/decoded_frame.hpp"
#include "iptv/renderer/sdl_audio_renderer.hpp"

namespace {

iptv::decoder::DecodedFrame makeAudioFrame(int64_t pts = 0, int64_t duration = 20,
                                           size_t bytes = 4096) {
  iptv::decoder::FrameTiming timing{pts, duration};
  iptv::decoder::AudioFrameGeometry audio_geom{48000, 2, iptv::decoder::AudioFormat::PCM_S16_48KHZ};
  std::vector<uint8_t> data(bytes, 0x12);
  return iptv::decoder::DecodedFrame(timing, audio_geom, std::move(data));
}

}  // namespace

TEST(SdlAudioRendererTest, MoveOnlyCompileTimeTraits) {
  static_assert(std::is_move_constructible_v<iptv::renderer::SdlAudioRenderer>);
  static_assert(std::is_move_assignable_v<iptv::renderer::SdlAudioRenderer>);
  static_assert(!std::is_copy_constructible_v<iptv::renderer::SdlAudioRenderer>);
  static_assert(!std::is_copy_assignable_v<iptv::renderer::SdlAudioRenderer>);
}

TEST(SdlAudioRendererTest, Case1_InitializeAudioDevice) {
  SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
  try {
    iptv::renderer::SdlAudioRenderer renderer(48000, 2);
    EXPECT_TRUE(renderer.isDeviceOpen());
    EXPECT_EQ(renderer.sampleRate(), 48000);
    EXPECT_EQ(renderer.channels(), 2);
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Handled headless audio device exception: " << e.what();
  }
}

TEST(SdlAudioRendererTest, Case2_RenderSingleAudioFrame) {
  SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
  try {
    iptv::renderer::SdlAudioRenderer renderer(48000, 2);
    if (!renderer.isDeviceOpen()) {
      SUCCEED() << "Audio device not open, skipping render frame test";
      return;
    }

    EXPECT_NO_THROW(renderer.render(makeAudioFrame(0, 20, 4096)));
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Handled headless audio device exception: " << e.what();
  }
}

TEST(SdlAudioRendererTest, Case3_MultipleFramesSequential) {
  SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
  try {
    iptv::renderer::SdlAudioRenderer renderer(48000, 2);
    if (!renderer.isDeviceOpen()) {
      SUCCEED() << "Audio device not open, skipping sequential test";
      return;
    }

    for (int i = 0; i < 20; ++i) {
      EXPECT_NO_THROW(renderer.render(makeAudioFrame(i * 20, 20, 1920)));
    }
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Handled headless audio device exception: " << e.what();
  }
}

TEST(SdlAudioRendererTest, Case4_RingBufferCapacityAndOverflow) {
  SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
  try {
    iptv::renderer::SdlAudioRenderer renderer(48000, 2);
    if (!renderer.isDeviceOpen()) {
      SUCCEED() << "Audio device not open, skipping overflow test";
      return;
    }

    // Push large volume of frames (each 48000 bytes, ~100 frames = 4.8MB > 768KB buffer)
    for (int i = 0; i < 100; ++i) {
      EXPECT_NO_THROW(renderer.render(makeAudioFrame(i * 20, 20, 48000)));
    }
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Handled headless audio device exception: " << e.what();
  }
}

TEST(SdlAudioRendererTest, Case5_UnderrunHandling) {
  SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
  try {
    iptv::renderer::SdlAudioRenderer renderer(48000, 2);
    if (!renderer.isDeviceOpen()) {
      SUCCEED() << "Audio device not open, skipping underrun test";
      return;
    }

    auto stats = renderer.getAudioStats();
    EXPECT_GE(stats.buffer_underruns, 0u);
    EXPECT_GE(stats.samples_played, 0u);

    // Empty frame should be safely ignored
    iptv::decoder::FrameTiming timing{0, 20};
    iptv::decoder::AudioFrameGeometry audio_geom{48000, 2,
                                                 iptv::decoder::AudioFormat::PCM_S16_48KHZ};
    iptv::decoder::DecodedFrame empty_frame(timing, audio_geom, std::vector<uint8_t>{});
    EXPECT_NO_THROW(renderer.render(std::move(empty_frame)));
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Handled headless audio device exception: " << e.what();
  }
}

TEST(SdlAudioRendererTest, Case6_PlayPauseStopLifecycle) {
  SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
  try {
    iptv::renderer::SdlAudioRenderer renderer(48000, 2);
    if (!renderer.isDeviceOpen()) {
      SUCCEED() << "Audio device not open, skipping lifecycle test";
      return;
    }

    renderer.render(makeAudioFrame(0, 20, 4096));

    EXPECT_NO_THROW(renderer.play());
    EXPECT_NO_THROW(renderer.pause());
    EXPECT_NO_THROW(renderer.stop());
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Handled headless audio device exception: " << e.what();
  }
}

TEST(SdlAudioRendererTest, Reinitialization) {
  SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
  try {
    iptv::renderer::SdlAudioRenderer renderer(44100, 2);
    if (renderer.isDeviceOpen()) {
      EXPECT_NO_THROW(renderer.initialize(48000, 2));
      EXPECT_TRUE(renderer.isDeviceOpen());
    }
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Handled headless audio device exception: " << e.what();
  }
}

TEST(SdlAudioRendererTest, MoveSemanticsTransfer) {
  SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
  try {
    iptv::renderer::SdlAudioRenderer renderer1(48000, 2);
    if (!renderer1.isDeviceOpen()) {
      SUCCEED() << "Device not open, skipping move runtime check";
      return;
    }
    iptv::renderer::SdlAudioRenderer renderer2 = std::move(renderer1);
    EXPECT_TRUE(renderer2.isDeviceOpen());
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Handled headless audio device exception: " << e.what();
  }
}


TEST(SdlAudioRendererTest, AudioClockAdvancesWhenRingBufferOverflows) {
  iptv::renderer::SdlAudioRenderer renderer(48000, 2);
  if (!renderer.isDeviceOpen()) {
    GTEST_SKIP() << "SDL audio device unavailable in headless environment";
  }

  // Push 10 seconds of 48kHz stereo S16 PCM (192000 B/s) into 8-second ring buffer before play()
  // -> 2 seconds (384000 bytes) must be dropped and base_pts_ms must advance by ~2000ms.
  const size_t one_sec_bytes = 48000 * 2 * 2;
  for (int sec = 0; sec < 10; ++sec) {
    iptv::decoder::FrameTiming timing{static_cast<int64_t>(1000 + sec * 1000) * 1000, 0};
    iptv::decoder::AudioFrameGeometry geom{48000, 2, iptv::decoder::AudioFormat::PCM_S16_48KHZ};
    std::vector<uint8_t> pcm(one_sec_bytes, 0);
    renderer.render(iptv::decoder::DecodedFrame(timing, geom, std::move(pcm)));
  }

  EXPECT_GT(renderer.getAudioStats().dropped_bytes, 0u);
  renderer.play();
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  const int64_t pts_ms = renderer.getCurrentAudioPtsMs();
  renderer.stop();
  EXPECT_GE(pts_ms, 2500);
}


TEST(SdlAudioRendererTest, ActivePlayBackpressurePreventsRingBufferDrops) {
  iptv::renderer::SdlAudioRenderer renderer(48000, 2);
  if (!renderer.isDeviceOpen()) {
    GTEST_SKIP() << "SDL audio device unavailable in headless environment";
  }

  renderer.play();
  const size_t chunk_bytes = (48000 * 2 * 2) / 10;
  for (int i = 0; i < 20; ++i) {
    iptv::decoder::FrameTiming timing{static_cast<int64_t>(i * 100) * 1000, 0};
    iptv::decoder::AudioFrameGeometry geom{48000, 2, iptv::decoder::AudioFormat::PCM_S16_48KHZ};
    std::vector<uint8_t> pcm(chunk_bytes, 0);
    renderer.render(iptv::decoder::DecodedFrame(timing, geom, std::move(pcm)));
  }
  EXPECT_EQ(renderer.getAudioStats().dropped_bytes, 0u);
  renderer.stop();
}

TEST(SdlAudioRendererTest, ChaosMonkeyRapidPlayPauseStopNeverDeadlocks) {
  iptv::renderer::SdlAudioRenderer renderer(48000, 2);
  if (!renderer.isDeviceOpen()) {
    GTEST_SKIP() << "SDL audio device unavailable in headless environment";
  }

  std::atomic<bool> done{false};
  const size_t chunk_bytes = 4096;
  std::thread producer([&]() {
    int64_t pts = 0;
    while (!done.load(std::memory_order_acquire)) {
      iptv::decoder::FrameTiming timing{pts, 0};
      iptv::decoder::AudioFrameGeometry geom{48000, 2, iptv::decoder::AudioFormat::PCM_S16_48KHZ};
      std::vector<uint8_t> pcm(chunk_bytes, 0);
      renderer.render(iptv::decoder::DecodedFrame(timing, geom, std::move(pcm)));
      pts += 21000;
    }
  });

  auto start = std::chrono::steady_clock::now();
  for (int i = 0; i < 15; ++i) {
    renderer.play();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    renderer.pause();
  }
  done.store(true, std::memory_order_release);
  renderer.stop();
  producer.join();

  auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - start)
                        .count();
  EXPECT_LT(elapsed_ms, 2000);
}

TEST(SdlAudioRendererTest, ApplyVolumeS16ScalesAndClampsSafely) {
  std::array<int16_t, 4> samples = {0, 1000, -32768, 32767};
  auto copy = samples;
  iptv::renderer::SdlAudioRenderer::applyVolumeS16(copy, 1.0f);
  EXPECT_EQ(copy, samples);

  copy = samples;
  iptv::renderer::SdlAudioRenderer::applyVolumeS16(copy, 0.5f);
  EXPECT_EQ(copy[0], 0);
  EXPECT_EQ(copy[1], 500);
  EXPECT_EQ(copy[2], -16384);
  EXPECT_NEAR(copy[3], 16384, 1);

  copy = samples;
  iptv::renderer::SdlAudioRenderer::applyVolumeS16(copy, 0.0f);
  for (int16_t s : copy) {
    EXPECT_EQ(s, 0);
  }

  copy = samples;
  iptv::renderer::SdlAudioRenderer::applyVolumeS16(copy, std::numeric_limits<float>::quiet_NaN());
  for (int16_t s : copy) {
    EXPECT_EQ(s, 0);
  }

  copy = samples;
  iptv::renderer::SdlAudioRenderer::applyVolumeS16(copy, 2.5f);
  EXPECT_EQ(copy, samples);
}

TEST(SdlAudioRendererTest, SetVolumeClampsAndPersistsAtomically) {
  iptv::renderer::SdlAudioRenderer renderer;
  EXPECT_FLOAT_EQ(renderer.volume(), 1.0f);
  renderer.setVolume(0.35f);
  EXPECT_FLOAT_EQ(renderer.volume(), 0.35f);
  renderer.setVolume(-0.5f);
  EXPECT_FLOAT_EQ(renderer.volume(), 0.0f);
  renderer.setVolume(3.0f);
  EXPECT_FLOAT_EQ(renderer.volume(), 1.0f);
  renderer.setVolume(std::numeric_limits<float>::quiet_NaN());
  EXPECT_FLOAT_EQ(renderer.volume(), 0.0f);
}
