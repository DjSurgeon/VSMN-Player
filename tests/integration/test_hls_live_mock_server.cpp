#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <thread>

#include "httplib.h"
#include "iptv/network/http_client.hpp"
#include "iptv/network/http_init.hpp"
#include "iptv/network/network_component.hpp"
#include "iptv/player/playback_orchestrator.hpp"

using namespace std::chrono_literals;

// ----------------------------------------------------------------------------
// Test fixture: sets up an httplib::Server on an ephemeral port in a background thread.
// ----------------------------------------------------------------------------
class HlsLiveMockServer : public ::testing::Test {
 protected:
  static void SetUpTestSuite() { iptv::network::initialize(); }
  static void TearDownTestSuite() { iptv::network::shutdown(); }

  // Member data
  httplib::Server svr;
  std::jthread server_thread;
  int port = 0;
  std::string base_url;
  std::atomic<uint64_t> sequence;

  void SetUp() override {
    // Bind to ephemeral port and get the assigned port
    port = svr.bind_to_any_port("127.0.0.1");
    base_url = "http://127.0.0.1:" + std::to_string(port);

    // Sequence starts at 100
    sequence.store(100);

    // Route: /live/playlist.m3u8 -> dynamic sliding-window M3U8
    svr.Get("/live/playlist.m3u8", [this](const httplib::Request&, httplib::Response& res) {
      auto seq = sequence.load(std::memory_order_relaxed);
      std::string playlist =
          "#EXTM3U\r\n"
          "#EXT-X-VERSION:3\r\n"
          "#EXT-X-TARGETDURATION:2\r\n"
          "#EXT-X-MEDIA-SEQUENCE:" +
          std::to_string(seq) +
          "\r\n"
          "#EXTINF:2.0,\r\n"
          "segment_" +
          std::to_string(seq) +
          ".ts\r\n"
          "#EXTINF:2.0,\r\n"
          "segment_" +
          std::to_string(seq + 1) +
          ".ts\r\n"
          "#EXTINF:2.0,\r\n"
          "segment_" +
          std::to_string(seq + 2) + ".ts\r\n";
      res.set_content(playlist, "application/x-mpegurl");
      // Increment sequence after serving
      sequence.store(seq + 1, std::memory_order_relaxed);
    });

    // Route: /live/segment_*.ts -> 188 bytes of 0x47
    // Use a path pattern; httplib supports wildcard matching
    svr.Get("/live/segment_*.ts", [](const httplib::Request&, httplib::Response& res) {
      std::vector<uint8_t> ts_data(188, 0x47);
      res.set_content(std::string(ts_data.begin(), ts_data.end()), "video/MP2T");
    });

    // Route: /live/error403.m3u8 -> 403 Forbidden
    svr.Get("/live/error403.m3u8", [](const httplib::Request&, httplib::Response& res) {
      res.status = 403;
      res.set_content("Forbidden", "text/plain");
    });

    // Start listening in a background thread
    server_thread = std::jthread([this]() { svr.listen_after_bind(); });
  }

  void TearDown() override {
    svr.stop();
    if (server_thread.joinable()) {
      server_thread.join();
    }
  }
};

// ============================================================================
// Test 1: LiveSlidingWindowSequenceAdvances
// ============================================================================
TEST_F(HlsLiveMockServer, LiveSlidingWindowSequenceAdvances) {
  // Download playlist at sequence 100
  auto res1 = iptv::network::HttpClient().download(base_url + "/live/playlist.m3u8");
  // HttpResponse is move-only; check success via isSuccess()
  EXPECT_TRUE(res1.isSuccess());

  std::string body1;
  // Get body via const reference (no move needed)
  body1 = std::string(res1.getBody().begin(), res1.getBody().end());

  // Verify initial sequence is 100
  EXPECT_NE(body1.find("#EXT-X-MEDIA-SEQUENCE:100"), std::string::npos)
      << "First playlist should have EXT-X-MEDIA-SEQUENCE:100";

  // Small delay to let the server increment the sequence
  std::this_thread::sleep_for(50ms);

  // Download again - sequence should now be 101
  auto res2 = iptv::network::HttpClient().download(base_url + "/live/playlist.m3u8");
  EXPECT_TRUE(res2.isSuccess());

  std::string body2;
  body2 = std::string(res2.getBody().begin(), res2.getBody().end());

  // Second playlist should have sequence 101
  EXPECT_NE(body2.find("#EXT-X-MEDIA-SEQUENCE:101"), std::string::npos)
      << "Second playlist should have EXT-X-MEDIA-SEQUENCE:101 after increment";

  // Segments should have shifted: first segment should now be segment_101.ts
  EXPECT_NE(body2.find("segment_101.ts"), std::string::npos)
      << "Second playlist should contain segment_101.ts";

  // segment_102.ts should also appear (seq+2 after increment)
  EXPECT_NE(body2.find("segment_102.ts"), std::string::npos)
      << "Second playlist should contain segment_102.ts";
}

// ============================================================================
// Test 2: PlaybackOrchestratorLivePlaybackConsumesStream
// ============================================================================
TEST_F(HlsLiveMockServer, PlaybackOrchestratorLivePlaybackConsumesStream) {
  // Create real HttpClient and NetworkComponent
  auto http_client = std::make_unique<iptv::network::HttpClient>();
  auto network = std::make_unique<iptv::network::NetworkComponent>(std::move(http_client));

  iptv::player::PlaybackOrchestrator orchestrator(std::move(network));

  // Initialize orchestrator on the live playlist
  orchestrator.start(base_url + "/live/playlist.m3u8");

  // Wait briefly for segment download into output queue
  std::this_thread::sleep_for(300ms);

  // Call orchestrator.stop() - verify clean shutdown
  orchestrator.stop();

  // Verify stop didn't hang (basic smoke test)
  // The orchestrator should have attempted to download segments;
  // we just verify cooperative cancellation works.
}

// ============================================================================
// Test 3: PlaybackOrchestratorCancellationLatencyUnder150ms
// ============================================================================
TEST_F(HlsLiveMockServer, PlaybackOrchestratorCancellationLatencyUnder150ms) {
  auto http_client = std::make_unique<iptv::network::HttpClient>();
  auto network = std::make_unique<iptv::network::NetworkComponent>(std::move(http_client));

  iptv::player::PlaybackOrchestrator orchestrator(std::move(network));

  // Start orchestrator on live stream
  orchestrator.start(base_url + "/live/playlist.m3u8");

  // Measure time taken by orchestrator.stop()
  auto start = std::chrono::steady_clock::now();
  orchestrator.stop();
  auto end = std::chrono::steady_clock::now();
  auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

  // Assert stop() joins and returns in <= 150ms
  EXPECT_LE(elapsed_ms, 150) << "orchestrator.stop() should return in <= 150ms, but took "
                             << elapsed_ms << "ms";
}

// ============================================================================
// Test 4: PlaybackOrchestratorHandlesHttp403WithoutHanging
// ============================================================================
TEST_F(HlsLiveMockServer, PlaybackOrchestratorHandlesHttp403WithoutHanging) {
  auto http_client = std::make_unique<iptv::network::HttpClient>();
  auto network = std::make_unique<iptv::network::NetworkComponent>(std::move(http_client));

  iptv::player::PlaybackOrchestrator orchestrator(std::move(network));

  // Start orchestrator on error403.m3u8
  orchestrator.start(base_url + "/live/error403.m3u8");

  // Call orchestrator.stop() - should return cleanly without infinite retry hang
  auto start = std::chrono::steady_clock::now();
  orchestrator.stop();
  auto end = std::chrono::steady_clock::now();
  auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

  // Assert clean shutdown without infinite retry hang or unhandled exception
  EXPECT_LE(elapsed_ms, 500) << "orchestrator.stop() on 403 should return within 500ms, but took "
                             << elapsed_ms << "ms";
}
TEST_F(HlsLiveMockServer, PlaybackOrchestratorSkipsSeparateAudioWhenDefaultIsMuxed) {
  httplib::Server local_svr;
  std::atomic<int> alt_audio_hits{0};

  local_svr.Get("/master.m3u8", [](const httplib::Request&, httplib::Response& res) {
    res.set_content(
        "#EXTM3U\n"
        "#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID=\"audios\",NAME=\"Castellano\",DEFAULT=YES\n"
        "#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID=\"audios\",NAME=\"Original\",DEFAULT=NO,URI=\"alt_audio."
        "m3u8\"\n"
        "#EXT-X-STREAM-INF:BANDWIDTH=3000000,RESOLUTION=1280x720,AUDIO=\"audios\"\n"
        "video.m3u8\n",
        "application/vnd.apple.mpegurl");
  });
  local_svr.Get("/video.m3u8", [](const httplib::Request&, httplib::Response& res) {
    res.set_content(
        "#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:2\n#EXT-X-MEDIA-SEQUENCE:1\n"
        "#EXTINF:2.0,\nseg1.ts\n#EXT-X-ENDLIST\n",
        "application/vnd.apple.mpegurl");
  });
  local_svr.Get("/seg1.ts", [](const httplib::Request&, httplib::Response& res) {
    res.set_content(std::string(188, '\x47'), "video/mp2t");
  });
  local_svr.Get("/alt_audio.m3u8", [&](const httplib::Request&, httplib::Response& res) {
    alt_audio_hits.fetch_add(1, std::memory_order_relaxed);
    res.set_content("#EXTM3U\n#EXT-X-ENDLIST\n", "application/vnd.apple.mpegurl");
  });

  int local_port = local_svr.bind_to_any_port("127.0.0.1");
  ASSERT_GT(local_port, 0);
  std::jthread t([&]() { local_svr.listen_after_bind(); });

  auto nc = std::make_unique<iptv::network::NetworkComponent>(
      std::make_unique<iptv::network::HttpClient>());
  iptv::player::PlaybackOrchestrator orch(std::move(nc));
  orch.start("http://127.0.0.1:" + std::to_string(local_port) + "/master.m3u8");
  std::this_thread::sleep_for(std::chrono::milliseconds(250));
  orch.stop();
  local_svr.stop();
  t.join();

  EXPECT_EQ(alt_audio_hits.load(), 0);
  EXPECT_TRUE(orch.getAudioQueue().empty());
}

TEST_F(HlsLiveMockServer, PlaybackOrchestratorDownloadsSeparateAudioRenditionInParallel) {
  httplib::Server local_svr;
  std::atomic<int> audio_hits{0};

  local_svr.Get("/master.m3u8", [](const httplib::Request&, httplib::Response& res) {
    res.set_content(
        "#EXTM3U\n"
        "#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID=\"program_audio\",NAME=\"Italiano\",DEFAULT=YES,"
        "AUTOSELECT=YES,URI=\"audio.m3u8\"\n"
        "#EXT-X-STREAM-INF:BANDWIDTH=3000000,RESOLUTION=1280x720,AUDIO=\"program_audio\"\n"
        "video.m3u8\n",
        "application/vnd.apple.mpegurl");
  });
  local_svr.Get("/video.m3u8", [](const httplib::Request&, httplib::Response& res) {
    res.set_content(
        "#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:2\n#EXT-X-MEDIA-SEQUENCE:1\n"
        "#EXTINF:2.0,\nseg1.ts\n#EXT-X-ENDLIST\n",
        "application/vnd.apple.mpegurl");
  });
  local_svr.Get("/seg1.ts", [](const httplib::Request&, httplib::Response& res) {
    res.set_content(std::string(188, '\x47'), "video/mp2t");
  });
  local_svr.Get("/audio.m3u8", [](const httplib::Request&, httplib::Response& res) {
    res.set_content(
        "#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:2\n#EXT-X-MEDIA-SEQUENCE:1\n"
        "#EXTINF:2.0,\naudio_seg1.aac\n#EXT-X-ENDLIST\n",
        "application/vnd.apple.mpegurl");
  });
  local_svr.Get("/audio_seg1.aac", [&](const httplib::Request&, httplib::Response& res) {
    audio_hits.fetch_add(1, std::memory_order_relaxed);
    res.set_content(std::string(64, '\xFF'), "audio/aac");
  });

  int local_port = local_svr.bind_to_any_port("127.0.0.1");
  ASSERT_GT(local_port, 0);
  std::jthread t([&]() { local_svr.listen_after_bind(); });

  auto nc = std::make_unique<iptv::network::NetworkComponent>(
      std::make_unique<iptv::network::HttpClient>());
  iptv::player::PlaybackOrchestrator orch(std::move(nc));
  orch.start("http://127.0.0.1:" + std::to_string(local_port) + "/master.m3u8");

  for (int i = 0; i < 40 && orch.getAudioQueue().empty(); ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
  }
  const bool got_audio = !orch.getAudioQueue().empty();
  orch.stop();
  local_svr.stop();
  t.join();

  EXPECT_GT(audio_hits.load(), 0);
  EXPECT_TRUE(got_audio);
}
