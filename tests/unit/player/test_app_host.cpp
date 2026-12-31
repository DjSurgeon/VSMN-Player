#include <gtest/gtest.h>

#include <atomic>
#include <thread>

#include "iptv/player/app_host.hpp"

namespace iptv::player {
namespace {

TEST(AppHostTest, HeadlessLifecycleSurvivesIdlePlayingStoppedTransitions) {
  AppHostConfig cfg;
  cfg.headless = true;
  cfg.initial_url = "https://example.com/live.m3u8";

  AppHost host(cfg);
  EXPECT_TRUE(host.isWindowOpen());
  EXPECT_EQ(host.state(), AppHostState::Idle);
  EXPECT_EQ(host.renderer(), nullptr);

  host.presentIdleFrame();
  EXPECT_EQ(host.idleFrames(), 1U);

  host.presentFrame(decoder::DecodedFrame{decoder::FrameTiming{}, decoder::VideoFrameGeometry{},
                                          std::vector<uint8_t>{}});
  EXPECT_EQ(host.state(), AppHostState::Playing);
  EXPECT_EQ(host.renderedFrames(), 1U);

  host.setState(AppHostState::Stopped);
  EXPECT_TRUE(host.isWindowOpen());
  host.presentIdleFrame();
  EXPECT_EQ(host.idleFrames(), 2U);

  host.close();
  EXPECT_FALSE(host.isWindowOpen());
  EXPECT_EQ(host.state(), AppHostState::Closed);

  host.presentIdleFrame();
  EXPECT_EQ(host.idleFrames(), 2U);
}

TEST(AppHostTest, HotSwapSessionHooksIsThreadSafeUnderConcurrency) {
  AppHostConfig cfg;
  cfg.headless = true;
  AppHost host(cfg);

  std::atomic<bool> done{false};
  std::thread writer([&]() {
    for (int i = 0; i < 2000; ++i) {
      gui::GuiOverlayHooks hooks;
      hooks.read_telemetry = [i]() {
        gui::PlayerState st;
        st.bitrate_kbps = static_cast<uint32_t>(i);
        return st;
      };
      host.updateSessionHooks(std::move(hooks));
    }
    done.store(true, std::memory_order_release);
  });

  uint64_t reads = 0;
  while (!done.load(std::memory_order_acquire)) {
    auto h = host.activeHooks();
    if (h && h->read_telemetry) {
      (void)h->read_telemetry();
      ++reads;
    }
  }
  writer.join();

  auto final_hooks = host.activeHooks();
  ASSERT_NE(final_hooks, nullptr);
  ASSERT_TRUE(static_cast<bool>(final_hooks->read_telemetry));
  EXPECT_EQ(final_hooks->read_telemetry().bitrate_kbps, 1999U);
  EXPECT_GE(reads, 0U);
}

}  // namespace
}  // namespace iptv::player
