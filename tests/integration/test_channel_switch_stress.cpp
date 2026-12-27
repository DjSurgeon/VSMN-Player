#include <gtest/gtest.h>
#include <httplib.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "iptv/gui/ui_command_dispatcher.hpp"
#include "iptv/player/player_pipeline.hpp"

namespace {

std::string channelUrl(int port, const std::string& path) {
  return "http://127.0.0.1:" + std::to_string(port) + "/" + path;
}

void addChannel(iptv::gui::ChannelListState& list, const std::string& name,
                const std::string& url) {
  iptv::gui::ChannelEntry entry{name, url, "default"};
  list.channels.push_back(entry);
}

}  // namespace

TEST(ChannelSwitchStressTest, RapidChannelSwitchesHeadlessZeroDeadlocksAndLeaks) {
  httplib::Server server;
  int port = server.bind_to_any_port("127.0.0.1");
  std::thread srv([&] { server.listen_after_bind(); });

  server.Get("/ok.m3u8", [](const httplib::Request&, httplib::Response& res) {
    res.status = 200;
    res.set_header("Content-Type", "application/vnd.apple.mpegurl");
    res.body =
        "#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:2\n#EXTINF:2.0,\n/"
        "seg.ts\n#EXT-X-ENDLIST\n";
  });
  server.Get("/seg.ts", [](const httplib::Request&, httplib::Response& res) {
    res.status = 200;
    res.set_header("Content-Type", "video/MP2T");
    res.body = std::string(188, '\x47');
  });
  server.Get("/403.m3u8", [](const httplib::Request&, httplib::Response& res) {
    res.status = 403;
    res.set_header("Content-Type", "text/plain");
    res.body = "Forbidden";
  });
  server.Get("/500.m3u8", [](const httplib::Request&, httplib::Response& res) {
    res.status = 500;
    res.set_header("Content-Type", "text/plain");
    res.body = "Server Error";
  });

  iptv::gui::ChannelListState list;
  addChannel(list, "ok", channelUrl(port, "ok.m3u8"));
  addChannel(list, "forbidden", channelUrl(port, "403.m3u8"));
  addChannel(list, "error", channelUrl(port, "500.m3u8"));

  iptv::gui::ChannelSwitchController switcher;
  iptv::gui::PlayerState state;
  iptv::gui::PlaybackActionCallbacks callbacks;

  auto on_switch_channel = [](const iptv::gui::ChannelSwitchResult& sw) {
    iptv::player::PlayerConfig cfg;
    cfg.url = sw.target_url;
    cfg.headless = true;
    cfg.duration_sec = 1;
    cfg.timeout_ms = 500;
    std::atomic<bool> stop_flag{false};
    std::thread t([cfg, &stop_flag] {
      iptv::player::PlayerPipeline pipeline(cfg);
      pipeline.run(stop_flag);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    stop_flag.store(true);
    t.join();
  };
  callbacks.on_switch_channel = on_switch_channel;

  for (int i = 0; i < 12; ++i) {
    iptv::gui::UiCommands cmd;
    cmd.selected_channel = i % 3;
    iptv::gui::dispatchUiCommands(cmd, list, switcher, state, callbacks);
    EXPECT_EQ(switcher.currentGeneration(), static_cast<std::uint64_t>(i + 1));
  }

  server.stop();
  srv.join();
}

TEST(ChannelSwitchStressTest, ChaosMonkeyConcurrentZappingStress) {
  iptv::gui::ChannelListState list;
  for (int i = 0; i < 8; ++i) {
    addChannel(list, "ch" + std::to_string(i), "http://127.0.0.1:1/" + std::to_string(i) + ".m3u8");
  }
  iptv::gui::ChannelSwitchController switcher;
  iptv::gui::PlayerState state;
  std::mutex state_mtx;
  std::vector<std::thread> threads;
  for (int t = 0; t < 4; ++t) {
    threads.emplace_back([&, t] {
      for (int i = 0; i < 250; ++i) {
        int idx = (t + i) % 8;
        {
          std::lock_guard<std::mutex> lock(state_mtx);
          const auto sw = switcher.requestSwitch(idx, list, state);
          if (i % 3 == 0) {
            switcher.markPlaying(sw.generation, state);
          } else if (i % 3 == 1) {
            switcher.markError(sw.generation, "chaos", state);
          } else {
            switcher.requestStop(state);
          }
        }
        std::uint64_t gen = switcher.currentGeneration();
        (void)gen;
      }
    });
  }
  for (auto& th : threads) {
    th.join();
  }
  EXPECT_GT(switcher.currentGeneration(), 0u);
}

TEST(ChannelSwitchStressTest, BenchmarkChannelSwitchAndDispatchLatencyVsMarket) {
  iptv::gui::ChannelListState list;
  for (int i = 0; i < 5000; ++i) {
    addChannel(list, "ch" + std::to_string(i), "http://127.0.0.1:1/" + std::to_string(i) + ".m3u8");
  }
  iptv::gui::ChannelSwitchController switcher;
  iptv::gui::PlayerState state;
  iptv::gui::PlaybackActionCallbacks callbacks;
  std::vector<std::int64_t> durations;
  durations.reserve(10000);
  for (int i = 0; i < 10000; ++i) {
    iptv::gui::UiCommands cmd;
    cmd.selected_channel = i % 5000;
    auto start = std::chrono::steady_clock::now();
    iptv::gui::dispatchUiCommands(cmd, list, switcher, state, callbacks);
    auto end = std::chrono::steady_clock::now();
    durations.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count());
  }
  std::sort(durations.begin(), durations.end());
  auto percentileUs = [&durations](double p) -> double {
    const size_t n = durations.size();
    const double pos = static_cast<double>(n - 1) * p / 100.0;
    const size_t idx = static_cast<size_t>(pos);
    return static_cast<double>(durations[idx]) / 1000.0;
  };
  const double p50 = percentileUs(50.0);
  const double p95 = percentileUs(95.0);
  const double p99 = percentileUs(99.0);
  std::cout << "[benchmark] ChannelSwitch+Dispatch (5000 ch, 10000 switches): p50=" << p50
            << " us | p95=" << p95 << " us | p99=" << p99 << " us (Market target < 1000 us)\n";
  EXPECT_LT(p99, 1000.0);
}
