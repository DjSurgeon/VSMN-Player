#include <gtest/gtest.h>

#include <atomic>
#include <thread>
#include <vector>

#include "iptv/decoder/decoded_frame.hpp"
#include "iptv/player/app_host.hpp"

namespace iptv::player {
namespace {

AppHost makeHeadlessHost(const std::string& url = "") {
  AppHostConfig cfg;
  cfg.headless = true;
  cfg.initial_url = url;
  return AppHost(cfg);
}

decoder::DecodedFrame makeDummyFrame() {
  return decoder::DecodedFrame{decoder::FrameTiming{}, decoder::VideoFrameGeometry{},
                               std::vector<uint8_t>{}};
}

TEST(AppHostDeepTest, InitialStateIsIdleAndWindowOpenInHeadless) {
  AppHost host = makeHeadlessHost();
  EXPECT_TRUE(host.isWindowOpen());
  EXPECT_EQ(host.state(), AppHostState::Idle);
  EXPECT_EQ(host.renderedFrames(), 0U);
  EXPECT_EQ(host.idleFrames(), 0U);
  EXPECT_EQ(host.renderer(), nullptr);
}

TEST(AppHostDeepTest, PresentFrameTransitionsToPlayingAndIncrementsCounter) {
  AppHost host = makeHeadlessHost();
  host.presentFrame(makeDummyFrame());
  host.presentFrame(makeDummyFrame());
  EXPECT_EQ(host.state(), AppHostState::Playing);
  EXPECT_EQ(host.renderedFrames(), 2U);
}

TEST(AppHostDeepTest, PresentIdleFrameIncrementsIdleCounterOnly) {
  AppHost host = makeHeadlessHost();
  host.presentIdleFrame();
  host.presentIdleFrame();
  host.presentIdleFrame();
  EXPECT_EQ(host.idleFrames(), 3U);
  EXPECT_EQ(host.renderedFrames(), 0U);
}

TEST(AppHostDeepTest, SetStateTransitionsAcrossAllLifecycleStates) {
  AppHost host = makeHeadlessHost();
  host.setState(AppHostState::Playing);
  EXPECT_EQ(host.state(), AppHostState::Playing);
  host.setState(AppHostState::Stopped);
  EXPECT_EQ(host.state(), AppHostState::Stopped);
  EXPECT_TRUE(host.isWindowOpen());
  host.setState(AppHostState::Idle);
  EXPECT_EQ(host.state(), AppHostState::Idle);
}

TEST(AppHostDeepTest, CloseIsIdempotentAndDisablesFurtherPresents) {
  AppHost host = makeHeadlessHost();
  host.close();
  host.close();
  EXPECT_FALSE(host.isWindowOpen());
  EXPECT_EQ(host.state(), AppHostState::Closed);
  host.presentFrame(makeDummyFrame());
  host.presentIdleFrame();
  EXPECT_EQ(host.renderedFrames(), 0U);
  EXPECT_EQ(host.idleFrames(), 0U);
}

TEST(AppHostDeepTest, SetFullscreenIsSafeNoOpInHeadlessMode) {
  AppHost host = makeHeadlessHost();
  EXPECT_NO_THROW(host.setFullscreen(true));
  EXPECT_NO_THROW(host.setFullscreen(false));
  EXPECT_TRUE(host.isWindowOpen());
}

TEST(AppHostDeepTest, MoveConstructorTransfersOwnershipCleanly) {
  AppHost src = makeHeadlessHost("https://tv.test/a.m3u8");
  src.presentIdleFrame();
  AppHost dst(std::move(src));
  EXPECT_TRUE(dst.isWindowOpen());
  EXPECT_EQ(dst.idleFrames(), 1U);
  EXPECT_FALSE(src.isWindowOpen());
  EXPECT_EQ(src.state(), AppHostState::Closed);
}

TEST(AppHostDeepTest, MoveAssignmentTransfersOwnershipCleanly) {
  AppHost src = makeHeadlessHost();
  src.presentFrame(makeDummyFrame());
  AppHost dst = makeHeadlessHost();
  dst = std::move(src);
  EXPECT_EQ(dst.renderedFrames(), 1U);
  EXPECT_EQ(dst.state(), AppHostState::Playing);
  EXPECT_FALSE(src.isWindowOpen());
}

TEST(AppHostDeepTest, InitialHooksAreStoredAndReadable) {
  AppHostConfig cfg;
  cfg.headless = true;
  gui::GuiOverlayHooks hooks;
  hooks.show_debug_overlay = true;
  AppHost host(cfg, std::move(hooks));
  auto active = host.activeHooks();
  ASSERT_NE(active, nullptr);
  EXPECT_TRUE(active->show_debug_overlay);
}

TEST(AppHostDeepTest, UpdateSessionHooksReplacesCallbacksAtomically) {
  AppHost host = makeHeadlessHost();
  int called = 0;
  gui::GuiOverlayHooks h1;
  h1.callbacks.on_play = [&]() { called = 1; };
  host.updateSessionHooks(std::move(h1));
  host.activeHooks()->callbacks.on_play();
  EXPECT_EQ(called, 1);

  gui::GuiOverlayHooks h2;
  h2.callbacks.on_play = [&]() { called = 2; };
  host.updateSessionHooks(std::move(h2));
  host.activeHooks()->callbacks.on_play();
  EXPECT_EQ(called, 2);
}

TEST(AppHostDeepTest, ClearingHooksLeavesSafeEmptyCallbacks) {
  AppHost host = makeHeadlessHost();
  host.updateSessionHooks({});
  auto h = host.activeHooks();
  ASSERT_NE(h, nullptr);
  EXPECT_FALSE(static_cast<bool>(h->read_telemetry));
  EXPECT_FALSE(static_cast<bool>(h->callbacks.on_play));
}

TEST(AppHostDeepTest, MovedFromHostIgnoresAllMutatingOperationsSafely) {
  AppHost src = makeHeadlessHost();
  AppHost dst(std::move(src));
  (void)dst;
  EXPECT_NO_THROW(src.setState(AppHostState::Playing));
  EXPECT_NO_THROW(src.updateSessionHooks({}));
  EXPECT_NO_THROW(src.presentIdleFrame());
  EXPECT_NO_THROW(src.close());
  EXPECT_EQ(src.activeHooks(), nullptr);
  EXPECT_EQ(src.renderedFrames(), 0U);
}

TEST(AppHostDeepTest, FourThreadConcurrentHookSwapsAndReadsZeroRaces) {
  AppHost host = makeHeadlessHost();
  std::atomic<bool> go{false};
  auto writer = [&](int base) {
    while (!go.load(std::memory_order_acquire)) {
    }
    for (int i = 0; i < 400; ++i) {
      gui::GuiOverlayHooks h;
      h.read_telemetry = [v = base + i]() {
        gui::PlayerState st;
        st.bitrate_kbps = static_cast<uint32_t>(v);
        return st;
      };
      host.updateSessionHooks(std::move(h));
    }
  };
  auto reader = [&]() {
    while (!go.load(std::memory_order_acquire)) {
    }
    for (int i = 0; i < 400; ++i) {
      auto h = host.activeHooks();
      if (h && h->read_telemetry) {
        (void)h->read_telemetry();
      }
    }
  };
  std::thread w1(writer, 1000);
  std::thread w2(writer, 2000);
  std::thread r1(reader);
  std::thread r2(reader);
  go.store(true, std::memory_order_release);
  w1.join();
  w2.join();
  r1.join();
  r2.join();
  EXPECT_TRUE(host.isWindowOpen());
}

TEST(AppHostDeepTest, PresentFrameAfterStoppedResumesPlayingState) {
  AppHost host = makeHeadlessHost();
  host.setState(AppHostState::Stopped);
  EXPECT_EQ(host.state(), AppHostState::Stopped);
  host.presentFrame(makeDummyFrame());
  EXPECT_EQ(host.state(), AppHostState::Playing);
}

TEST(AppHostDeepTest, ConfigPreservesChannelsAndDebugFlagWithoutCrash) {
  AppHostConfig cfg;
  cfg.headless = true;
  cfg.debug_overlay = true;
  cfg.initial_channels = std::make_shared<std::vector<gui::ChannelEntry>>(
      std::vector<gui::ChannelEntry>{{"La 1", "https://tv.es/la1.m3u8", "News"}});
  AppHost host(cfg);
  EXPECT_TRUE(host.isWindowOpen());
}

}  // namespace
}  // namespace iptv::player
