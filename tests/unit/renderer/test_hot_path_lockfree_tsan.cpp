#include <gtest/gtest.h>

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <random>
#include <string>
#include <thread>

#include "iptv/gui/channel_switch_controller.hpp"
#include "iptv/player/app_host.hpp"
#include "iptv/renderer/sdl_audio_renderer.hpp"

namespace iptv::renderer {
namespace {

TEST(HotPathLockFreeTsanTest, FourThreadChaosStressAudioRenderHostAndZappingZeroRaces) {
  setenv("SDL_AUDIODRIVER", "dummy", 1);
  SdlAudioRenderer audio(48000, 2);

  player::AppHostConfig host_cfg;
  host_cfg.headless = true;
  player::AppHost host(host_cfg);

  gui::ChannelSwitchController switcher;
  constexpr int kIters = 2000;
  std::atomic<bool> start{false};

  std::thread audio_hot([&]() {
    std::array<int16_t, 512> pcm{};
    while (!start.load(std::memory_order_acquire)) {
    }
    for (int i = 0; i < kIters; ++i) {
      pcm.fill(static_cast<int16_t>((i % 2 == 0) ? 16000 : -16000));
      const float v = audio.volume();
      EXPECT_GE(v, 0.0f);
      EXPECT_LE(v, 1.0f);
      SdlAudioRenderer::applyVolumeS16(pcm, v);
      (void)audio.getCurrentAudioPtsMs();
    }
  });

  std::thread ui_chaos([&]() {
    std::mt19937 rng(0xBADC0DE1U);
    std::uniform_real_distribution<float> dist(-0.5f, 1.5f);
    while (!start.load(std::memory_order_acquire)) {
    }
    for (int i = 0; i < kIters; ++i) {
      if (i % 17 == 0) {
        audio.setVolume(std::numeric_limits<float>::quiet_NaN());
      } else {
        audio.setVolume(dist(rng));
      }
      if (i % 50 == 0) {
        audio.pause();
      } else if (i % 50 == 25) {
        audio.play();
      }
    }
  });

  std::thread render_hot([&]() {
    while (!start.load(std::memory_order_acquire)) {
    }
    for (int i = 0; i < kIters; ++i) {
      host.presentIdleFrame();
      auto h = host.activeHooks();
      if (h && h->read_telemetry) {
        const gui::PlayerState st = h->read_telemetry();
        (void)st.bitrate_kbps;
      }
    }
  });

  std::thread zapper([&]() {
    gui::ChannelListState list;
    for (int c = 0; c < 8; ++c) {
      list.channels.push_back(
          gui::ChannelEntry{"Ch " + std::to_string(c),
                            "https://example.com/ch" + std::to_string(c) + ".m3u8", "Live"});
    }
    gui::PlayerState zap_state;
    while (!start.load(std::memory_order_acquire)) {
    }
    for (int i = 0; i < kIters; ++i) {
      gui::GuiOverlayHooks hooks;
      hooks.read_telemetry = [i]() {
        gui::PlayerState st;
        st.bitrate_kbps = static_cast<uint32_t>(i);
        return st;
      };
      host.updateSessionHooks(std::move(hooks));
      (void)switcher.requestSwitch(static_cast<std::size_t>(i % 8), list, zap_state);
    }
  });

  start.store(true, std::memory_order_release);
  audio_hot.join();
  ui_chaos.join();
  render_hot.join();
  zapper.join();

  EXPECT_EQ(host.idleFrames(), static_cast<uint64_t>(kIters));
  EXPECT_EQ(switcher.currentGeneration(), static_cast<uint64_t>(kIters));
  host.close();
}

}  // namespace
}  // namespace iptv::renderer
