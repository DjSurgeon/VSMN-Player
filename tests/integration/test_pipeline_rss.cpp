#include <gtest/gtest.h>
#include <httplib.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>

#include "iptv/player/player_pipeline.hpp"

namespace {

int64_t readCurrentRssKb() {
  std::ifstream status("/proc/self/status");
  std::string line;
  while (std::getline(status, line)) {
    if (line.rfind("VmRSS:", 0) == 0) {
      std::istringstream iss(line.substr(6));
      int64_t kb = 0;
      iss >> kb;
      return kb;
    }
  }
  return 0;
}

}  // namespace

TEST(PlayerPipelineRssIntegration, HeadlessRunExitsCleanlyWithinBoundedRss) {
  httplib::Server server;
  std::atomic<int> seq{1};

  server.Get("/live.m3u8", [&](const httplib::Request&, httplib::Response& res) {
    int current = seq.fetch_add(1, std::memory_order_relaxed);
    std::ostringstream m3u8;
    m3u8 << "#EXTM3U\n"
         << "#EXT-X-VERSION:3\n"
         << "#EXT-X-TARGETDURATION:1\n"
         << "#EXT-X-MEDIA-SEQUENCE:" << current << "\n"
         << "#EXTINF:1.0,\nseg_" << current << ".ts\n"
         << "#EXTINF:1.0,\nseg_" << (current + 1) << ".ts\n";
    res.set_content(m3u8.str(), "application/vnd.apple.mpegurl");
  });

  // Synthetic 64KB payload per segment (188-byte aligned MPEG-TS sync bytes).
  std::string dummy_ts(188 * 340, '\0');
  for (size_t i = 0; i < dummy_ts.size(); i += 188) {
    dummy_ts[i] = static_cast<char>(0x47);
  }
  server.Get(R"(/seg_\d+\.ts)", [&](const httplib::Request&, httplib::Response& res) {
    res.set_content(dummy_ts, "video/mp2t");
  });

  int port = server.bind_to_any_port("127.0.0.1");
  ASSERT_GT(port, 0);
  std::jthread server_thread([&]() { server.listen_after_bind(); });

  const int64_t rss_before_kb = readCurrentRssKb();
  const auto t0 = std::chrono::steady_clock::now();

  iptv::player::PlayerConfig cfg;
  cfg.url = "http://127.0.0.1:" + std::to_string(port) + "/live.m3u8";
  cfg.headless = true;
  cfg.duration_sec = 2;
  cfg.timeout_ms = 2000;

  std::atomic<bool> stop_flag{false};
  {
    iptv::player::PlayerPipeline pipeline(cfg);
    pipeline.run(stop_flag);
  }

  const auto elapsed_ms =
      std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0)
          .count();
  const int64_t rss_after_kb = readCurrentRssKb();
  const double delta_rss_mb = static_cast<double>(rss_after_kb - rss_before_kb) / 1024.0;

  server.stop();
  server_thread.join();

  EXPECT_LT(elapsed_ms, 5000) << "PlayerPipeline hung or deadlocked during teardown";
  EXPECT_LT(delta_rss_mb, 150.0) << "Delta RSS exceeded 150 MB bound: " << delta_rss_mb << " MB";
}
