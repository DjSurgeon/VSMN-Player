#include <gtest/gtest.h>

#include "iptv/gui/gui_session.hpp"
#include "iptv/gui/telemetry_status_bar.hpp"
#include "iptv/player/player_pipeline.hpp"

namespace iptv::gui {

TEST(TelemetryStatusBarTest, ClassifySyncSeverityHandlesPositiveNegativeAndBoundaries) {
  EXPECT_EQ(classifySyncSeverity(0), SyncSeverity::Ok);
  EXPECT_EQ(classifySyncSeverity(40), SyncSeverity::Ok);
  EXPECT_EQ(classifySyncSeverity(-40), SyncSeverity::Ok);
  EXPECT_EQ(classifySyncSeverity(41), SyncSeverity::Warning);
  EXPECT_EQ(classifySyncSeverity(-41), SyncSeverity::Warning);
  EXPECT_EQ(classifySyncSeverity(120), SyncSeverity::Warning);
  EXPECT_EQ(classifySyncSeverity(-120), SyncSeverity::Warning);
  EXPECT_EQ(classifySyncSeverity(121), SyncSeverity::Critical);
  EXPECT_EQ(classifySyncSeverity(-121), SyncSeverity::Critical);
  EXPECT_EQ(classifySyncSeverity(-5000), SyncSeverity::Critical);
}

TEST(TelemetryStatusBarTest, FormatBytesAndBitrateCompactUseReadableUnits) {
  EXPECT_EQ(formatBytesCompact(0), "0 B");
  EXPECT_EQ(formatBytesCompact(512), "512 B");
  EXPECT_EQ(formatBytesCompact(1536), "1.5 KB");
  EXPECT_EQ(formatBytesCompact(2ULL * 1024ULL * 1024ULL), "2.0 MB");
  EXPECT_EQ(formatBitrateCompact(0), "0 kbps");
  EXPECT_EQ(formatBitrateCompact(850), "850 kbps");
  EXPECT_EQ(formatBitrateCompact(4500), "4.5 Mbps");
}

TEST(TelemetryStatusBarTest, PlayerStatusLabelCoversAllStates) {
  EXPECT_EQ(playerStatusLabel(PlayerStatus::Idle), "Idle");
  EXPECT_EQ(playerStatusLabel(PlayerStatus::Loading), "Loading");
  EXPECT_EQ(playerStatusLabel(PlayerStatus::Playing), "Playing");
  EXPECT_EQ(playerStatusLabel(PlayerStatus::Paused), "Paused");
  EXPECT_EQ(playerStatusLabel(PlayerStatus::Stopped), "Stopped");
  EXPECT_EQ(playerStatusLabel(PlayerStatus::Error), "Error");
}

TEST(TelemetryStatusBarTest, FormatTelemetrySummaryIncludesMetricsAndFallbackCodecs) {
  PlayerState s;
  s.fps = 59.9;
  s.sync_error_ms = 12;
  s.underruns = 2;
  s.dropped_bytes = 1536;
  s.bitrate_kbps = 4500;
  s.active_video_codec = "h264";
  s.active_audio_codec = "aac";
  EXPECT_EQ(formatTelemetrySummary(s),
            "FPS: 59.9 | Sync: +12ms | Underruns: 2 | Drop: 1.5 KB | 4.5 Mbps | h264/aac");
  PlayerState empty;
  empty.sync_error_ms = -5;
  EXPECT_EQ(formatTelemetrySummary(empty),
            "FPS: 0.0 | Sync: -5ms | Underruns: 0 | Drop: 0 B | 0 kbps | --/--");
}

TEST(TelemetryStatusBarTest, DebugOverlayDefaultsToDisabled) {
  iptv::player::PlayerConfig config;
  GuiOverlayHooks hooks;
  EXPECT_FALSE(config.debug_overlay);
  EXPECT_FALSE(hooks.show_debug_overlay);
}
}  // namespace iptv::gui
