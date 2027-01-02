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
#include "iptv/player/stream_error_policy.hpp"

namespace iptv::player {
namespace {

TEST(StreamErrorPolicyTest, ClassifiesFatal4xxAndTransient5xxStatuses) {
  EXPECT_EQ(classifyHttpStatus(200), StreamErrorClass::None);
  EXPECT_EQ(classifyHttpStatus(401), StreamErrorClass::Fatal);
  EXPECT_EQ(classifyHttpStatus(403), StreamErrorClass::Fatal);
  EXPECT_EQ(classifyHttpStatus(404), StreamErrorClass::Fatal);
  EXPECT_EQ(classifyHttpStatus(410), StreamErrorClass::Fatal);
  EXPECT_EQ(classifyHttpStatus(0), StreamErrorClass::Transient);
  EXPECT_EQ(classifyHttpStatus(408), StreamErrorClass::Transient);
  EXPECT_EQ(classifyHttpStatus(429), StreamErrorClass::Transient);
  EXPECT_EQ(classifyHttpStatus(500), StreamErrorClass::Transient);
  EXPECT_EQ(classifyHttpStatus(503), StreamErrorClass::Transient);
}

TEST(StreamErrorPolicyTest, ExtractsHttpStatusFromNetworkErrorMessages) {
  EXPECT_EQ(extractHttpStatusFromMessage("HTTP 403 Forbidden"), 403);
  EXPECT_EQ(extractHttpStatusFromMessage("Download failed with status 404"), 404);
  EXPECT_EQ(extractHttpStatusFromMessage("Server returned 503 Service Unavailable"), 503);
  EXPECT_EQ(extractHttpStatusFromMessage("Could not resolve host"), 0);
  EXPECT_EQ(extractHttpStatusFromMessage("Port 8080 connection refused"), 0);
}

TEST(StreamErrorPolicyTest, FatalHttp403FailsFastAfterMaxFatalAttempts) {
  StreamRetryTracker tracker;
  const auto d = tracker.recordFailure(403, "Forbidden", "https://tv.test/live.m3u8");
  EXPECT_EQ(d.error_class, StreamErrorClass::Fatal);
  EXPECT_FALSE(d.should_retry);
  EXPECT_EQ(d.backoff_ms, 0);
  EXPECT_EQ(d.consecutive_failures, 1);
  EXPECT_NE(d.formatted_error.find("HTTP 403"), std::string::npos);
  EXPECT_NE(d.formatted_error.find("fail-fast"), std::string::npos);
}

TEST(StreamErrorPolicyTest, FatalHttp404And410FailFastWithStructuredDiagnostics) {
  StreamRetryTracker t404;
  const auto d404 = t404.recordFailure(404, "Not Found", "https://tv.test/a.m3u8");
  EXPECT_FALSE(d404.should_retry);
  EXPECT_NE(d404.formatted_error.find("HTTP 404"), std::string::npos);

  StreamRetryTracker t410;
  const auto d410 = t410.recordFailure(410, "Gone", "https://tv.test/b.m3u8");
  EXPECT_FALSE(d410.should_retry);
  EXPECT_NE(d410.formatted_error.find("HTTP 410"), std::string::npos);
}

TEST(StreamErrorPolicyTest, TransientHttp500AppliesExponentialBackoffCappedAt2000Ms) {
  StreamRetryTracker tracker;
  const int expected_delays[5] = {200, 400, 800, 1600, 0};
  for (int i = 0; i < 5; ++i) {
    const auto d = tracker.recordFailure(500, "Internal Error", "https://tv.test/live.m3u8");
    EXPECT_EQ(d.error_class, StreamErrorClass::Transient);
    EXPECT_EQ(d.backoff_ms, expected_delays[i]);
    EXPECT_EQ(d.should_retry, i < 4);
  }
}

TEST(StreamErrorPolicyTest, TransientNetworkTimeoutZeroStatusRetriesUpToLimit) {
  StreamRetryPolicy p;
  p.max_transient_attempts = 3;
  p.initial_backoff_ms = 50;
  p.max_backoff_ms = 120;
  StreamRetryTracker tracker(p);
  EXPECT_EQ(tracker.recordFailure(0, "Timeout", "https://tv.test/live.m3u8").backoff_ms, 50);
  EXPECT_EQ(tracker.recordFailure(0, "Timeout", "https://tv.test/live.m3u8").backoff_ms, 100);
  const auto last = tracker.recordFailure(0, "Timeout", "https://tv.test/live.m3u8");
  EXPECT_FALSE(last.should_retry);
  EXPECT_NE(last.formatted_error.find("NETWORK"), std::string::npos);
}

TEST(StreamErrorPolicyTest, RecordSuccessResetsFailureCounterAndLastError) {
  StreamRetryTracker tracker;
  (void)tracker.recordFailure(503, "Busy", "https://tv.test/live.m3u8");
  EXPECT_EQ(tracker.consecutiveFailures(), 1);
  EXPECT_FALSE(tracker.lastError().empty());
  tracker.recordSuccess();
  EXPECT_EQ(tracker.consecutiveFailures(), 0);
  EXPECT_TRUE(tracker.lastError().empty());
}

TEST(StreamErrorPolicyTest, CustomPolicyBoundsAreEnforcedSafely) {
  StreamRetryPolicy weird{-5, 0, -100, -50};
  StreamRetryTracker tracker(weird);
  const auto d = tracker.recordFailure(500, "Err", "https://tv.test/x.m3u8");
  EXPECT_FALSE(d.should_retry);
  EXPECT_EQ(d.backoff_ms, 0);
}

TEST(StreamErrorPolicyTest, FormatStreamErrorIncludesStatusDetailUrlAndAction) {
  const std::string s = formatStreamError(502, "Bad Gateway", "http://a/b.m3u8", "retry");
  EXPECT_EQ(s, "[stream-error] HTTP 502 (Bad Gateway) | url=http://a/b.m3u8 | action=retry");
}

TEST(StreamErrorPolicyTest, ChaosMonkeyRandomStatusCodesNeverOverflowBackoffOrCrash) {
  std::mt19937 rng(0x5EED126U);
  std::uniform_int_distribution<int> code_dist(-100, 700);
  StreamRetryTracker tracker;
  for (int i = 0; i < 2000; ++i) {
    const int code = code_dist(rng);
    const auto d = tracker.recordFailure(code, "fuzz", "http://fuzz.test/s.m3u8");
    EXPECT_GE(d.backoff_ms, 0);
    EXPECT_LE(d.backoff_ms, 2000);
    if (i % 7 == 0) {
      tracker.recordSuccess();
    }
  }
}

TEST(StreamErrorPolicyTest, OrchestratorMock403SetsLastErrorAndFailsFast) {
  httplib::Server svr;
  svr.Get("/403.m3u8", [](const httplib::Request&, httplib::Response& res) {
    res.status = 403;
    res.set_content("Forbidden", "text/plain");
  });
  const int port = svr.bind_to_any_port("127.0.0.1");
  std::thread srv_thread([&]() { svr.listen_after_bind(); });

  auto net = std::make_unique<network::NetworkComponent>(std::make_unique<network::HttpClient>());
  PlaybackOrchestrator orch(std::move(net));
  orch.start("http://127.0.0.1:" + std::to_string(port) + "/403.m3u8");

  for (int i = 0; i < 40 && !orch.hasFatalError(); ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
  }
  EXPECT_TRUE(orch.hasFatalError());
  EXPECT_NE(orch.lastError().find("403"), std::string::npos);

  orch.stop();
  svr.stop();
  srv_thread.join();
}

TEST(StreamErrorPolicyTest, OrchestratorMock500RecoversAfterTransientFailures) {
  std::atomic<int> hits{0};
  httplib::Server svr;
  svr.Get("/flaky.m3u8", [&](const httplib::Request&, httplib::Response& res) {
    const int n = ++hits;
    if (n <= 2) {
      res.status = 500;
      res.set_content("Transient", "text/plain");
      return;
    }
    res.status = 200;
    res.set_content(
        "#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:2\n#EXTINF:2.0,\nseg0.ts\n#EXT-X-"
        "ENDLIST\n",
        "application/vnd.apple.mpegurl");
  });
  svr.Get("/seg0.ts", [](const httplib::Request&, httplib::Response& res) {
    res.status = 200;
    res.set_content(std::string(188, '\x47'), "video/mp2t");
  });
  const int port = svr.bind_to_any_port("127.0.0.1");
  std::thread srv_thread([&]() { svr.listen_after_bind(); });

  auto net = std::make_unique<network::NetworkComponent>(std::make_unique<network::HttpClient>());
  PlaybackOrchestrator orch(std::move(net));
  orch.start("http://127.0.0.1:" + std::to_string(port) + "/flaky.m3u8");

  for (int i = 0; i < 80 && hits.load() < 3; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }
  EXPECT_GE(hits.load(), 3);
  EXPECT_FALSE(orch.hasFatalError());

  orch.stop();
  svr.stop();
  srv_thread.join();
}

}  // namespace
}  // namespace iptv::player
