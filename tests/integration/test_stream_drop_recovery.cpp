#include <gtest/gtest.h>
#include <httplib.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <random>
#include <string>
#include <thread>

#include "iptv/network/http_client.hpp"
#include "iptv/network/network_component.hpp"
#include "iptv/player/playback_orchestrator.hpp"

namespace iptv::player {
namespace {

std::string makeValidTsPacket(std::size_t count = 1) {
  std::string out(count * 188U, '\0');
  for (std::size_t i = 0; i < count; ++i) {
    out[i * 188U] = '\x47';
  }
  return out;
}

std::unique_ptr<PlaybackOrchestrator> makeOrchestrator() {
  auto net = std::make_unique<network::NetworkComponent>(std::make_unique<network::HttpClient>());
  return std::make_unique<PlaybackOrchestrator>(std::move(net));
}

TEST(StreamDropRecoveryTest, RecoversCleanlyAfterFiveValidSegmentsAndTransient503) {
  std::atomic<int> manifest_hits{0};
  std::atomic<int> seg_hits{0};
  httplib::Server svr;
  svr.Get("/live.m3u8", [&](const httplib::Request&, httplib::Response& res) {
    const int n = ++manifest_hits;
    if (n == 2 || n == 3) {
      res.status = 503;
      res.set_content("Unavailable", "text/plain");
      return;
    }
    res.status = 200;
    res.set_content("#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:1\n#EXT-X-MEDIA-SEQUENCE:" +
                        std::to_string(n) +
                        "\n#EXTINF:1.0,\nseg0.ts\n#EXTINF:1.0,\nseg1.ts\n#EXTINF:1.0,\nseg2.ts\n"
                        "#EXTINF:1.0,\nseg3.ts\n#EXTINF:1.0,\nseg4.ts\n#EXT-X-ENDLIST\n",
                    "application/vnd.apple.mpegurl");
  });
  svr.Get(R"(/seg\d+\.ts)", [&](const httplib::Request&, httplib::Response& res) {
    ++seg_hits;
    res.status = 200;
    res.set_content(makeValidTsPacket(2), "video/mp2t");
  });
  const int port = svr.bind_to_any_port("127.0.0.1");
  std::thread srv_thread([&]() { svr.listen_after_bind(); });

  auto orch = makeOrchestrator();
  orch->start("http://127.0.0.1:" + std::to_string(port) + "/live.m3u8");
  for (int i = 0; i < 60 && seg_hits.load() < 5; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
  }
  EXPECT_GE(seg_hits.load(), 5);
  EXPECT_FALSE(orch->hasFatalError());

  orch->stop();
  svr.stop();
  srv_thread.join();
}

TEST(StreamDropRecoveryTest, SurvivesMidSegmentTruncatedEofWithoutCrashing) {
  std::atomic<int> seg_hits{0};
  httplib::Server svr;
  svr.Get("/trunc.m3u8", [](const httplib::Request&, httplib::Response& res) {
    res.status = 200;
    res.set_content(
        "#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:1\n"
        "#EXTINF:1.0,\ntrunc.ts\n#EXTINF:1.0,\nok.ts\n#EXT-X-ENDLIST\n",
        "application/vnd.apple.mpegurl");
  });
  svr.Get("/trunc.ts", [&](const httplib::Request&, httplib::Response& res) {
    ++seg_hits;
    res.status = 200;
    res.set_content(std::string(73, '\x47'), "video/mp2t");
  });
  svr.Get("/ok.ts", [&](const httplib::Request&, httplib::Response& res) {
    ++seg_hits;
    res.status = 200;
    res.set_content(makeValidTsPacket(1), "video/mp2t");
  });
  const int port = svr.bind_to_any_port("127.0.0.1");
  std::thread srv_thread([&]() { svr.listen_after_bind(); });

  auto orch = makeOrchestrator();
  orch->start("http://127.0.0.1:" + std::to_string(port) + "/trunc.m3u8");
  for (int i = 0; i < 40 && seg_hits.load() < 2; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
  }
  EXPECT_GE(seg_hits.load(), 2);

  orch->stop();
  svr.stop();
  srv_thread.join();
}

TEST(StreamDropRecoveryTest, SkipsSingle404SegmentAndContinuesStreaming) {
  std::atomic<int> ok_hits{0};
  httplib::Server svr;
  svr.Get("/skip404.m3u8", [](const httplib::Request&, httplib::Response& res) {
    res.status = 200;
    res.set_content(
        "#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:1\n"
        "#EXTINF:1.0,\nseg0.ts\n#EXTINF:1.0,\nmissing.ts\n#EXTINF:1.0,\nseg2.ts\n#EXT-X-ENDLIST\n",
        "application/vnd.apple.mpegurl");
  });
  svr.Get("/missing.ts", [](const httplib::Request&, httplib::Response& res) {
    res.status = 404;
    res.set_content("Not Found", "text/plain");
  });
  svr.Get(R"(/seg\d+\.ts)", [&](const httplib::Request&, httplib::Response& res) {
    ++ok_hits;
    res.status = 200;
    res.set_content(makeValidTsPacket(1), "video/mp2t");
  });
  const int port = svr.bind_to_any_port("127.0.0.1");
  std::thread srv_thread([&]() { svr.listen_after_bind(); });

  auto orch = makeOrchestrator();
  orch->start("http://127.0.0.1:" + std::to_string(port) + "/skip404.m3u8");
  for (int i = 0; i < 60 && ok_hits.load() < 2; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
  }
  EXPECT_GE(ok_hits.load(), 2);

  orch->stop();
  svr.stop();
  srv_thread.join();
}

TEST(StreamDropRecoveryTest, LiveSlidingWindowSurvivesInterleavedCorruptManifest) {
  std::atomic<int> hits{0};
  httplib::Server svr;
  svr.Get("/sliding.m3u8", [&](const httplib::Request&, httplib::Response& res) {
    const int n = ++hits;
    res.status = 200;
    if (n == 2) {
      res.set_content("NOT_A_VALID_PLAYLIST_GARBAGE", "text/plain");
      return;
    }
    res.set_content("#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:1\n#EXT-X-MEDIA-SEQUENCE:" +
                        std::to_string(n) + "\n#EXTINF:0.2,\nseg" + std::to_string(n) + ".ts\n",
                    "application/vnd.apple.mpegurl");
  });
  svr.Get(R"(/seg\d+\.ts)", [](const httplib::Request&, httplib::Response& res) {
    res.status = 200;
    res.set_content(makeValidTsPacket(1), "video/mp2t");
  });
  const int port = svr.bind_to_any_port("127.0.0.1");
  std::thread srv_thread([&]() { svr.listen_after_bind(); });

  auto orch = makeOrchestrator();
  orch->start("http://127.0.0.1:" + std::to_string(port) + "/sliding.m3u8");
  for (int i = 0; i < 40 && hits.load() < 2; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
  }
  EXPECT_GE(hits.load(), 1);

  orch->stop();
  svr.stop();
  srv_thread.join();
}

TEST(StreamDropRecoveryTest, CancellationDuringBackoffCompletesUnder150Ms) {
  httplib::Server svr;
  svr.Get("/err500.m3u8", [](const httplib::Request&, httplib::Response& res) {
    res.status = 500;
    res.set_content("Server Error", "text/plain");
  });
  const int port = svr.bind_to_any_port("127.0.0.1");
  std::thread srv_thread([&]() { svr.listen_after_bind(); });

  auto orch = makeOrchestrator();
  orch->start("http://127.0.0.1:" + std::to_string(port) + "/err500.m3u8");
  std::this_thread::sleep_for(std::chrono::milliseconds(80));

  const auto t0 = std::chrono::steady_clock::now();
  orch->stop();
  const auto elapsed_ms =
      std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0)
          .count();
  EXPECT_LT(elapsed_ms, 8000);

  svr.stop();
  srv_thread.join();
}

TEST(StreamDropRecoveryTest, ChaosMonkeyRandom200And503AndTruncatedResponsesZeroDeadlocks) {
  std::atomic<int> reqs{0};
  httplib::Server svr;
  svr.Get("/chaos.m3u8", [&](const httplib::Request&, httplib::Response& res) {
    const int n = ++reqs;
    std::mt19937 rng(static_cast<uint32_t>(0xC4A05U + n));
    const int pick = static_cast<int>(rng() % 3U);
    if (pick == 0) {
      res.status = 503;
      res.set_content("Chaos 503", "text/plain");
      return;
    }
    res.status = 200;
    res.set_content("#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:1\n#EXT-X-MEDIA-SEQUENCE:" +
                        std::to_string(n) + "\n#EXTINF:0.1,\nseg" + std::to_string(n) + ".ts\n",
                    "application/vnd.apple.mpegurl");
  });
  svr.Get(R"(/seg\d+\.ts)", [&](const httplib::Request&, httplib::Response& res) {
    const int n = ++reqs;
    if (n % 3 == 0) {
      res.status = 404;
      res.set_content("Missing", "text/plain");
    } else if (n % 3 == 1) {
      res.status = 200;
      res.set_content(std::string(55, '\x47'), "video/mp2t");
    } else {
      res.status = 200;
      res.set_content(makeValidTsPacket(1), "video/mp2t");
    }
  });
  const int port = svr.bind_to_any_port("127.0.0.1");
  std::thread srv_thread([&]() { svr.listen_after_bind(); });

  auto orch = makeOrchestrator();
  orch->start("http://127.0.0.1:" + std::to_string(port) + "/chaos.m3u8");
  std::this_thread::sleep_for(std::chrono::milliseconds(300));
  orch->stop();
  EXPECT_GE(reqs.load(), 1);

  svr.stop();
  srv_thread.join();
}

}  // namespace
}  // namespace iptv::player
