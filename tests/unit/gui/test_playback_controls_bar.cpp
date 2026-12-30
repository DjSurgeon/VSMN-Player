#include <gtest/gtest.h>

#include <limits>

#include "iptv/gui/playback_controls_bar.hpp"

namespace iptv::gui {

TEST(PlaybackControlsBarTest, CapabilitiesMatrixCoversAllPlayerStatuses) {
  auto check = [](PlayerStatus status, const ControlCapabilities& expected) {
    const ControlCapabilities caps = computeControlCapabilities(status);
    EXPECT_EQ(caps.can_play, expected.can_play);
    EXPECT_EQ(caps.can_pause, expected.can_pause);
    EXPECT_EQ(caps.can_stop, expected.can_stop);
    EXPECT_EQ(caps.show_pause_button, expected.show_pause_button);
  };

  check(PlayerStatus::Idle, ControlCapabilities{true, false, false, false});
  check(PlayerStatus::Loading, ControlCapabilities{false, false, true, false});
  check(PlayerStatus::Playing, ControlCapabilities{false, true, true, true});
  check(PlayerStatus::Paused, ControlCapabilities{true, false, true, false});
  check(PlayerStatus::Stopped, ControlCapabilities{true, false, false, false});
  check(PlayerStatus::Error, ControlCapabilities{true, false, false, false});
}

TEST(PlaybackControlsBarTest, ClampVolumeHandlesBoundsAndNonFiniteValues) {
  EXPECT_FLOAT_EQ(clampVolume(-0.5f), 0.0f);
  EXPECT_FLOAT_EQ(clampVolume(0.0f), 0.0f);
  EXPECT_FLOAT_EQ(clampVolume(0.42f), 0.42f);
  EXPECT_FLOAT_EQ(clampVolume(1.0f), 1.0f);
  EXPECT_FLOAT_EQ(clampVolume(2.5f), 1.0f);
  EXPECT_FLOAT_EQ(clampVolume(std::numeric_limits<float>::quiet_NaN()), 0.0f);
  EXPECT_FLOAT_EQ(clampVolume(-std::numeric_limits<float>::infinity()), 0.0f);
  EXPECT_FLOAT_EQ(clampVolume(std::numeric_limits<float>::infinity()), 1.0f);
}

TEST(PlaybackControlsBarTest, MuteToggleRemembersAndRestoresLastUnmutedVolume) {
  float last_unmuted = 1.0f;
  EXPECT_FLOAT_EQ(computeMuteToggleVolume(0.65f, last_unmuted), 0.0f);
  EXPECT_FLOAT_EQ(last_unmuted, 0.65f);
  EXPECT_FLOAT_EQ(computeMuteToggleVolume(0.0f, last_unmuted), 0.65f);
}

TEST(PlaybackControlsBarTest, MuteToggleFromZeroWithZeroMemoryFallsBackToFullVolume) {
  float last_unmuted = 0.0f;
  EXPECT_FLOAT_EQ(computeMuteToggleVolume(0.0f, last_unmuted), 1.0f);
  EXPECT_FLOAT_EQ(last_unmuted, 1.0f);
}

TEST(PlaybackControlsBarTest, FormatQualityLabelCoversAutoHeightAndBitrateFallback) {
  EXPECT_EQ(formatQualityLabel(-1, 1080, 5000), "Auto");
  EXPECT_EQ(formatQualityLabel(0, 1080, 5000), "1080p");
  EXPECT_EQ(formatQualityLabel(1, 0, 2500), "2500 kbps");
  EXPECT_EQ(formatQualityLabel(2, 0, 0), "Variant 2");
}

}  // namespace iptv::gui
