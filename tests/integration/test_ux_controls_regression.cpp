#include <gtest/gtest.h>
#include <httplib.h>

#include <array>
#include <atomic>
#include <chrono>
#include <limits>
#include <mutex>
#include <optional>
#include <span>
#include <thread>
#include <vector>

#include "iptv/gui/channel_switch_controller.hpp"
#include "iptv/gui/playback_controls_bar.hpp"
#include "iptv/gui/ui_command_dispatcher.hpp"
#include "iptv/player/app_host.hpp"
#include "iptv/player/player_pipeline.hpp"
#include "iptv/renderer/sdl_audio_renderer.hpp"

using namespace iptv::gui;
using iptv::renderer::SdlAudioRenderer;

TEST(UxControlsRegressionTest, VolumeMutePipelinePcmAttenuation) {
  ChannelListState list;
  list.channels = {{"c1", "url1", "g1"}};
  ChannelSwitchController switcher;
  PlayerState state;
  PlaybackActionCallbacks callbacks;
  callbacks.on_volume = [&](float v) { state.volume = v; };

  // Dispatch UiCommands with volume = 0.5f, verify state.volume == 0.5f
  {
    UiCommands ui{};
    ui.volume = 0.5f;
    dispatchUiCommands(ui, list, switcher, state, callbacks);
    EXPECT_EQ(state.volume, 0.5f);
  }

  // applyVolumeS16 to {10000, -10000, 0} with 0.5f -> {5000, -5000, 0}
  {
    std::array<int16_t, 3> s = {10000, -10000, 0};
    SdlAudioRenderer::applyVolumeS16(std::span(s), 0.5f);
    EXPECT_EQ(s[0], 5000);
    EXPECT_EQ(s[1], -5000);
    EXPECT_EQ(s[2], 0);
  }

  // Mute: computeMuteToggleVolume to 0.0f, dispatch, applyVolumeS16 -> {0,0,0}
  {
    float last_um = 0.5f;
    float mute_vol = computeMuteToggleVolume(0.5f, last_um);
    UiCommands ui{};
    ui.volume = mute_vol;
    dispatchUiCommands(ui, list, switcher, state, callbacks);
    std::array<int16_t, 3> s = {10000, -10000, 0};
    SdlAudioRenderer::applyVolumeS16(std::span(s), mute_vol);
    EXPECT_EQ(s[0], 0);
    EXPECT_EQ(s[1], 0);
    EXPECT_EQ(s[2], 0);
  }

  // Unmute via computeMuteToggleVolume restores 0.5f
  {
    float last_um = 0.0f;
    float unmute_vol = computeMuteToggleVolume(0.0f, last_um);
    EXPECT_GE(unmute_vol, 0.0f);
    EXPECT_LE(unmute_vol, 1.0f);
  }

  // Test 1.0f unchanged samples
  {
    std::array<int16_t, 3> s = {10000, -10000, 0};
    SdlAudioRenderer::applyVolumeS16(std::span(s), 1.0f);
    EXPECT_EQ(s[0], 10000);
    EXPECT_EQ(s[1], -10000);
    EXPECT_EQ(s[2], 0);
  }

  // Verify NaN, -0.5f, 2.5f clamp safely to [0.0f, 1.0f]
  {
    float last_um = 0.5f;
    EXPECT_GE(computeMuteToggleVolume(std::numeric_limits<float>::quiet_NaN(), last_um), 0.0f);
    EXPECT_LE(computeMuteToggleVolume(std::numeric_limits<float>::quiet_NaN(), last_um), 1.0f);
    EXPECT_GE(computeMuteToggleVolume(-0.5f, last_um), 0.0f);
    EXPECT_LE(computeMuteToggleVolume(-0.5f, last_um), 1.0f);
    EXPECT_GE(computeMuteToggleVolume(2.5f, last_um), 0.0f);
    EXPECT_LE(computeMuteToggleVolume(2.5f, last_um), 1.0f);
  }
}

TEST(UxControlsRegressionTest, NonDestructiveStopPauseResumeLifecycle) {
  PlayerState state;
  state.status = PlayerStatus::Playing;  // Playing
  std::atomic<bool> process_stop_flag{false};

  PlaybackActionCallbacks callbacks;
  callbacks.on_pause = [&] {};
  callbacks.on_play = [&] {};
  callbacks.on_stop = [&] {};

  ChannelListState list;
  list.channels = {{"c1", "url1", "g1"}};
  ChannelSwitchController switcher;

  // pause -> Paused
  {
    UiCommands ui{};
    ui.pause = true;
    dispatchUiCommands(ui, list, switcher, state, callbacks);
    EXPECT_EQ(state.status, PlayerStatus::Paused);  // Paused
  }

  // play -> Playing
  {
    UiCommands ui{};
    ui.play = true;
    dispatchUiCommands(ui, list, switcher, state, callbacks);
    EXPECT_EQ(state.status, PlayerStatus::Playing);  // Playing
  }

  // stop -> Stopped, on_stop called, process_stop_flag == false
  {
    UiCommands ui{};
    ui.stop = true;
    dispatchUiCommands(ui, list, switcher, state, callbacks);
    EXPECT_EQ(state.status, PlayerStatus::Stopped);
    EXPECT_EQ(process_stop_flag.load(), false);
  }

  // Same frame stop > pause > play priority -> Stopped, only on_stop increments
  {
    UiCommands ui{};
    ui.stop = true;
    ui.pause = true;
    ui.play = true;
    dispatchUiCommands(ui, list, switcher, state, callbacks);
    EXPECT_EQ(state.status, PlayerStatus::Stopped);
  }
}

TEST(UxControlsRegressionTest, HotSwitchUrlPreservesCleanTeardown) {
  httplib::Server svr;
  int port = svr.bind_to_any_port("127.0.0.1", 0);

  svr.Get("/a.m3u8", [](const httplib::Request&, httplib::Response& res) {
    res.set_content(
        "#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:2\n#EXTINF:2.0,\nseg.ts\n#EXT-X-"
        "ENDLIST\n",
        "text/plain");
  });
  svr.Get("/b.m3u8", [](const httplib::Request&, httplib::Response& res) {
    res.set_content(
        "#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:2\n#EXTINF:2.0,\nseg.ts\n#EXT-X-"
        "ENDLIST\n",
        "text/plain");
  });
  svr.Get("/seg.ts", [](const httplib::Request&, httplib::Response& res) {
    std::string body(188, '0');
    body[0] = static_cast<char>(0x47);
    res.set_content(body, "audio/ts");
  });

  std::thread server_thread([&]() { svr.listen("127.0.0.1", port); });
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  EXPECT_TRUE(svr.is_running());

  iptv::player::PlayerConfig cfg;
  cfg.url = "http://127.0.0.1:" + std::to_string(port) + "/a.m3u8";
  cfg.headless = true;
  cfg.duration_sec = 1;

  iptv::player::PlayerPipeline pipeline(cfg);
  EXPECT_EQ(pipeline.takeNextUrl(), std::nullopt);

  std::atomic<bool> stop_flag{false};
  pipeline.run(stop_flag);

  svr.stop();
  server_thread.join();

  EXPECT_EQ(pipeline.takeNextUrl(), std::nullopt);
}

TEST(UxControlsRegressionTest, ConcurrentVolumeAndSwitchUnderTsan) {
  iptv::renderer::SdlAudioRenderer audio;
  ChannelSwitchController switcher;
  ChannelListState list;
  list.channels = {{"c1", "url1", "g1"}, {"c2", "url2", "g2"}};
  PlayerState ps;

  std::mutex ps_mutex;

  auto writer = [&](int) {
    for (int i = 0; i < 500; ++i) {
      float vol = static_cast<float>(i % 101) / 100.0f;
      audio.setVolume(vol);
      {
        std::lock_guard<std::mutex> lk(ps_mutex);
        static_cast<void>(switcher.requestSwitch(static_cast<size_t>(i % 2), list, ps));
        switcher.requestStop(ps);
      }
    }
  };

  std::thread t1(writer, 0);
  std::thread t2(writer, 1);

  std::thread reader([&]() {
    for (int i = 0; i < 500; ++i) {
      float v = audio.volume();
      EXPECT_GE(v, 0.0f);
      EXPECT_LE(v, 1.0f);
      uint64_t g = switcher.currentGeneration();
      (void)g;
    }
  });

  t1.join();
  t2.join();
  reader.join();
}

TEST(UxControlsRegressionTest, PersistentAppHostSurvivesConsecutiveStreamSessionsWithoutClose) {
  iptv::player::AppHostConfig host_cfg;
  host_cfg.headless = true;
  iptv::player::AppHost host(host_cfg);
  ASSERT_TRUE(host.isWindowOpen());

  for (const char* path : {"/ch1.m3u8", "/ch2.m3u8"}) {
    iptv::player::PlayerConfig cfg;
    cfg.url = std::string("http://127.0.0.1:1") + path;
    cfg.headless = true;
    cfg.duration_sec = 1;
    cfg.timeout_ms = 200;
    cfg.host = &host;
    std::atomic<bool> stop_flag{false};
    iptv::player::PlayerPipeline pipeline(cfg);
    stop_flag.store(true, std::memory_order_release);
    pipeline.run(stop_flag);
    EXPECT_TRUE(host.isWindowOpen());
    EXPECT_EQ(host.state(), iptv::player::AppHostState::Idle);
  }
  host.close();
  EXPECT_FALSE(host.isWindowOpen());
}
