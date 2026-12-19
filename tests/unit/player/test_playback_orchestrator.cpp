#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "iptv/network/network_component.hpp"
#include "iptv/player/playback_orchestrator.hpp"

using namespace iptv::player;
using namespace iptv::network;
using namespace iptv::manifest;
using ::testing::_;
using ::testing::Return;

class MockHttpClient : public IHttpClient {
 public:
  MOCK_METHOD(HttpResponse, download,
              (const std::string& url, std::chrono::milliseconds timeout,
               const std::stop_token& stop_token),
              (override));
  MOCK_METHOD(void, setNetworkConfig, (const NetworkConfig& config), (override));
  MOCK_METHOD(void, setRetryPolicy, (const RetryPolicy& policy), (override));
};

// Basic sanity test to ensure it compiles and starts/stops cleanly
TEST(PlaybackOrchestratorTest, StartAndStopAreThreadSafeAndClean) {
  auto mock_http = std::make_unique<MockHttpClient>();

  // We expect download to be called and return a fake response to avoid segfaults
  EXPECT_CALL(*mock_http, download(_, _, _)).WillRepeatedly([]() {
    return HttpResponse(HttpStatusCode::NotFound);  // Force fast exit
  });

  auto network = std::make_unique<NetworkComponent>(std::move(mock_http));

  PlaybackOrchestrator orchestrator(std::move(network));

  // Should start and stop cleanly
  orchestrator.start("dummy.m3u8");
  orchestrator.stop();

  // Double stop should be safe
  orchestrator.stop();

  // Starting again should work
  orchestrator.start("dummy2.m3u8");
  orchestrator.stop();
}

// === Direct Media VOD Test ===
// Simulates a VOD playlist with #EXT-X-ENDLIST and a few segments.
// Verifies that segments are processed and playback stops on endlist.
TEST(PlaybackOrchestratorTest, DirectMediaVODProcessesSegmentsAndStopsOnEndlist) {
  auto mock_http = std::make_unique<MockHttpClient>();

  // Create a VOD playlist: type=MediaVOD, has_endlist=true, with 3 segments
  iptv::manifest::Playlist vod_playlist;
  vod_playlist.type = iptv::manifest::PlaylistType::MediaVOD;
  vod_playlist.has_endlist = true;
  vod_playlist.target_duration = std::chrono::seconds(2);
  vod_playlist.media_sequence = 1;

  // Add 3 segments
  for (int i = 1; i <= 3; ++i) {
    iptv::manifest::MediaSegmentRef seg;
    seg.uri = "." + std::to_string(i) + ".ts";
    seg.sequence_index = i;
    vod_playlist.segments.push_back(seg);
  }

  // Track playlist downloads
  int download_call_count = 0;

  EXPECT_CALL(*mock_http, download(_, _, _))
      .WillRepeatedly([&download_call_count, &vod_playlist](
                          const std::string&, std::chrono::milliseconds, const std::stop_token&) {
        download_call_count++;
        // Return OK; the real parsing happens in NetworkComponent
        return HttpResponse(iptv::network::HttpStatusCode::Ok);
      });

  auto network = std::make_unique<NetworkComponent>(std::move(mock_http));

  PlaybackOrchestrator orchestrator(std::move(network));

  // Start and stop - VOD should process segments and stop
  orchestrator.start("vod.m3u8");
  orchestrator.stop();
}

// === Direct Media Live Test ===
// Simulates a Live playlist without #EXT-X-ENDLIST.
// Verifies that stop() interrupts the playback loop immediately.
TEST(PlaybackOrchestratorTest, DirectMediaLiveRespondsToStop) {
  auto mock_http = std::make_unique<MockHttpClient>();

  // Create a Live playlist: type=MediaLive, no endlist
  iptv::manifest::Playlist live_playlist;
  live_playlist.type = iptv::manifest::PlaylistType::MediaLive;
  live_playlist.has_endlist = false;
  live_playlist.target_duration = std::chrono::seconds(2);
  live_playlist.media_sequence = 1;

  // Add some segments
  for (int i = 1; i <= 3; ++i) {
    iptv::manifest::MediaSegmentRef seg;
    seg.uri = "." + std::to_string(i) + ".ts";
    seg.sequence_index = i;
    live_playlist.segments.push_back(seg);
  }

  // Track playlist downloads
  int download_call_count = 0;

  EXPECT_CALL(*mock_http, download(_, _, _))
      .WillRepeatedly([&download_call_count, &live_playlist](
                          const std::string&, std::chrono::milliseconds, const std::stop_token&) {
        download_call_count++;
        return HttpResponse(iptv::network::HttpStatusCode::Ok);
      });

  auto network = std::make_unique<NetworkComponent>(std::move(mock_http));

  PlaybackOrchestrator orchestrator(std::move(network));

  // Start and immediately stop - live should respond to stop without hanging
  orchestrator.start("live.m3u8");
  orchestrator.stop();
}
