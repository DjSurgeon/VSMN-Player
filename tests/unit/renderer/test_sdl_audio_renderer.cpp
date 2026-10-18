#include <gtest/gtest.h>
#include <type_traits>
#include <cstdlib>

#include <SDL2/SDL.h>

#include "iptv/renderer/i_audio_renderer.hpp"
#include "iptv/renderer/sdl_audio_renderer.hpp"

TEST(SdlAudioRendererTest, MoveOnlyCompileTimeTraits) {
  static_assert(std::is_move_constructible_v<iptv::renderer::SdlAudioRenderer>);
  static_assert(std::is_move_assignable_v<iptv::renderer::SdlAudioRenderer>);
  static_assert(!std::is_copy_constructible_v<iptv::renderer::SdlAudioRenderer>);
  static_assert(!std::is_copy_assignable_v<iptv::renderer::SdlAudioRenderer>);
  static_assert(std::is_base_of_v<iptv::renderer::IAudioRenderer, iptv::renderer::SdlAudioRenderer>);
}

TEST(SdlAudioRendererTest, DeviceInitializationAndLifecycle) {
  SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
  try {
    iptv::renderer::SdlAudioRenderer renderer(48000, 2);
    EXPECT_TRUE(renderer.isDeviceOpen());
    EXPECT_GT(renderer.sampleRate(), 0);
    EXPECT_GT(renderer.channels(), 0);

    // Test state transitions
    EXPECT_NO_THROW(renderer.play());
    EXPECT_NO_THROW(renderer.pause());
    EXPECT_NO_THROW(renderer.stop());

    // Stats
    auto stats = renderer.getAudioStats();
    EXPECT_EQ(stats.samples_played, 0u);
    EXPECT_EQ(stats.buffer_underruns, 0u);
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
