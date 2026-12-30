#include <gtest/gtest.h>

#include <limits>

#include "iptv/gui/loading_overlay.hpp"

namespace iptv::gui {

TEST(LoadingOverlayTest, ShowsBufferingDuringLoadingAndPlaylistLoad) {
  LoadingOverlayState overlay;
  PlayerState player;
  player.status = PlayerStatus::Loading;

  const auto mode1 = updateLoadingOverlay(overlay, player, false, 0.25f);
  EXPECT_EQ(mode1, LoadingOverlayMode::Buffering);
  EXPECT_GT(overlay.spinner_phase_rad, 0.0f);

  player.status = PlayerStatus::Idle;
  const auto mode2 = updateLoadingOverlay(overlay, player, true, 0.25f);
  EXPECT_EQ(mode2, LoadingOverlayMode::Buffering);
}

TEST(LoadingOverlayTest, ShowsReconnectOnErrorAndAfterStallThreshold) {
  LoadingOverlayState overlay;
  PlayerState player;
  player.status = PlayerStatus::Error;
  EXPECT_EQ(updateLoadingOverlay(overlay, player, false, 0.1f), LoadingOverlayMode::Reconnect);

  player.status = PlayerStatus::Playing;
  player.fps = 0.0;
  EXPECT_EQ(updateLoadingOverlay(overlay, player, false, 0.2f), LoadingOverlayMode::Hidden);
  EXPECT_EQ(updateLoadingOverlay(overlay, player, false, 0.5f), LoadingOverlayMode::Buffering);
  EXPECT_EQ(updateLoadingOverlay(overlay, player, false, 3.4f), LoadingOverlayMode::Reconnect);
}

TEST(LoadingOverlayTest, ResetsStallWhenFramesResumeAndIgnoresInvalidDelta) {
  LoadingOverlayState overlay;
  PlayerState player;
  player.status = PlayerStatus::Playing;
  player.fps = 0.0;

  EXPECT_EQ(updateLoadingOverlay(overlay, player, false, -1.0f), LoadingOverlayMode::Hidden);
  EXPECT_EQ(updateLoadingOverlay(overlay, player, false, std::numeric_limits<float>::quiet_NaN()),
            LoadingOverlayMode::Hidden);
  EXPECT_FLOAT_EQ(overlay.stall_sec, 0.0f);

  EXPECT_EQ(updateLoadingOverlay(overlay, player, false, 2.0f), LoadingOverlayMode::Buffering);
  player.fps = 25.0;
  EXPECT_EQ(updateLoadingOverlay(overlay, player, false, 0.1f), LoadingOverlayMode::Hidden);
  EXPECT_FLOAT_EQ(overlay.stall_sec, 0.0f);
}

}  // namespace iptv::gui
