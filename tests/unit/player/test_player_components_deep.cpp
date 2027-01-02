#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "iptv/network/http_client.hpp"
#include "iptv/network/network_component.hpp"
#include "iptv/player/playback_orchestrator.hpp"
#include "iptv/player/player_pipeline.hpp"
#include "iptv/player/stream_error_policy.hpp"

namespace iptv::player {
namespace {

TEST(PlayerComponentsDeepTest, PlayerConfigDefaultsAreSafe) {
  PlayerConfig cfg;
  EXPECT_TRUE(cfg.url.empty());
  EXPECT_FALSE(cfg.headless);
  EXPECT_FALSE(cfg.debug_overlay);
  EXPECT_EQ(cfg.duration_sec, 0);
  EXPECT_GT(cfg.timeout_ms, 0);
  EXPECT_EQ(cfg.host, nullptr);
}

TEST(PlayerComponentsDeepTest, PlayerStatsDefaultsAreZeroed) {
  PlayerStats st;
  EXPECT_EQ(st.frames_rendered, 0U);
  EXPECT_DOUBLE_EQ(st.current_fps, 0.0);
  EXPECT_EQ(st.sync_error_ms, 0);
  EXPECT_EQ(st.buffer_underruns, 0U);
  EXPECT_TRUE(st.active_video_codec.empty());
  EXPECT_TRUE(st.active_audio_codec.empty());
}

TEST(PlayerComponentsDeepTest, PlayerPipelineStopWithoutRunIsIdempotent) {
  PlayerConfig cfg;
  cfg.headless = true;
  PlayerPipeline pipe(cfg);
  EXPECT_NO_THROW(pipe.stop());
  EXPECT_NO_THROW(pipe.stop());
}

TEST(PlayerComponentsDeepTest, PlayerPipelineTakeNextUrlInitiallyEmpty) {
  PlayerConfig cfg;
  cfg.headless = true;
  PlayerPipeline pipe(cfg);
  EXPECT_FALSE(pipe.takeNextUrl().has_value());
}

TEST(PlayerComponentsDeepTest, PlayerPipelineGetStatsSafeBeforeRun) {
  PlayerConfig cfg;
  cfg.headless = true;
  PlayerPipeline pipe(cfg);
  const PlayerStats st = pipe.getStats();
  EXPECT_EQ(st.frames_rendered, 0U);
}

TEST(PlayerComponentsDeepTest, OrchestratorInitialStateHasNoFatalError) {
  auto net = std::make_unique<network::NetworkComponent>(std::make_unique<network::HttpClient>());
  PlaybackOrchestrator orch(std::move(net));
  EXPECT_FALSE(orch.hasFatalError());
  EXPECT_TRUE(orch.lastError().empty());
}

TEST(PlayerComponentsDeepTest, OrchestratorRepeatedStopWithoutStartIsSafe) {
  auto net = std::make_unique<network::NetworkComponent>(std::make_unique<network::HttpClient>());
  PlaybackOrchestrator orch(std::move(net));
  EXPECT_NO_THROW(orch.stop());
  EXPECT_NO_THROW(orch.stop());
}

TEST(PlayerComponentsDeepTest, OrchestratorQueuesAreEmptyInitially) {
  auto net = std::make_unique<network::NetworkComponent>(std::make_unique<network::HttpClient>());
  PlaybackOrchestrator orch(std::move(net));
  EXPECT_TRUE(orch.getQueue().empty());
  EXPECT_TRUE(orch.getAudioQueue().empty());
}

TEST(PlayerComponentsDeepTest, RetryTrackerAllowsTwoFatalAttemptsWhenConfigured) {
  StreamRetryPolicy p;
  p.max_fatal_attempts = 2;
  StreamRetryTracker t(p);
  EXPECT_TRUE(t.recordFailure(403, "Forbidden", "http://a/b.m3u8").should_retry);
  EXPECT_FALSE(t.recordFailure(403, "Forbidden", "http://a/b.m3u8").should_retry);
}

TEST(PlayerComponentsDeepTest, RetryTrackerClassifies408And429And502And504AsTransient) {
  EXPECT_EQ(classifyHttpStatus(408), StreamErrorClass::Transient);
  EXPECT_EQ(classifyHttpStatus(429), StreamErrorClass::Transient);
  EXPECT_EQ(classifyHttpStatus(502), StreamErrorClass::Transient);
  EXPECT_EQ(classifyHttpStatus(504), StreamErrorClass::Transient);
}

TEST(PlayerComponentsDeepTest, RetryTrackerSuccessCodes204And206ResetState) {
  StreamRetryTracker t;
  (void)t.recordFailure(503, "Busy", "http://a/b.m3u8");
  EXPECT_EQ(t.consecutiveFailures(), 1);
  const auto d = t.recordFailure(204, "No Content", "http://a/b.m3u8");
  EXPECT_EQ(d.error_class, StreamErrorClass::None);
  EXPECT_EQ(t.consecutiveFailures(), 0);
  EXPECT_EQ(classifyHttpStatus(206), StreamErrorClass::None);
}

TEST(PlayerComponentsDeepTest, FormatStreamErrorHandlesEmptyDetailUrlAndAction) {
  EXPECT_EQ(formatStreamError(404, "", "", ""), "[stream-error] HTTP 404");
  EXPECT_EQ(formatStreamError(0, "", "", ""), "[stream-error] NETWORK");
}

TEST(PlayerComponentsDeepTest, ExtractHttpStatusIgnoresNonHttpNumbersAndFindsFirstValid) {
  EXPECT_EQ(extractHttpStatusFromMessage("Error 12345 then HTTP 502 bad gateway"), 502);
  EXPECT_EQ(extractHttpStatusFromMessage("timeout after 3000ms"), 0);
  EXPECT_EQ(extractHttpStatusFromMessage("status=401"), 401);
}

TEST(PlayerComponentsDeepTest, ClassifyUnknown4xxAsFatalAndNegativeAsTransient) {
  EXPECT_EQ(classifyHttpStatus(451), StreamErrorClass::Fatal);
  EXPECT_EQ(classifyHttpStatus(-1), StreamErrorClass::Transient);
}

TEST(PlayerComponentsDeepTest, ExponentialBackoffNeverExceedsConfiguredCap) {
  StreamRetryPolicy p;
  p.max_transient_attempts = 20;
  p.initial_backoff_ms = 100;
  p.max_backoff_ms = 500;
  StreamRetryTracker t(p);
  for (int i = 0; i < 19; ++i) {
    const auto d = t.recordFailure(503, "Busy", "http://a/b.m3u8");
    EXPECT_TRUE(d.should_retry);
    EXPECT_LE(d.backoff_ms, 500);
    EXPECT_GE(d.backoff_ms, 100);
  }
}

}  // namespace
}  // namespace iptv::player
