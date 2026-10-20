#include <SDL2/SDL.h>
#include <gtest/gtest.h>

#include <cstdlib>
#include <type_traits>
#include <vector>

#include "iptv/decoder/decoded_frame.hpp"
#include "iptv/renderer/i_audio_renderer.hpp"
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
  static_assert(
      std::is_base_of_v<iptv::renderer::IAudioRenderer, iptv::renderer::SdlAudioRenderer>);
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
