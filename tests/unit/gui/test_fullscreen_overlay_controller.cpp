#include <gtest/gtest.h>

#include <limits>

#include "iptv/gui/fullscreen_overlay_controller.hpp"

namespace iptv::gui {

TEST(FullscreenOverlayControllerTest, ToggleSavesAndRestoresSidePanelState) {
  FullscreenOverlayState state;
  bool side_panel_open = true;

  EXPECT_TRUE(toggleFullscreenState(state, side_panel_open));
  EXPECT_TRUE(state.fullscreen);
  EXPECT_FALSE(side_panel_open);
  EXPECT_TRUE(state.controls_visible);

  EXPECT_FALSE(toggleFullscreenState(state, side_panel_open));
  EXPECT_FALSE(state.fullscreen);
  EXPECT_TRUE(side_panel_open);
  EXPECT_TRUE(state.controls_visible);
}

TEST(FullscreenOverlayControllerTest, RestoresClosedSidePanelWhenItWasClosed) {
  FullscreenOverlayState state;
  bool side_panel_open = false;

  EXPECT_TRUE(setFullscreenState(state, true, side_panel_open));
  EXPECT_FALSE(side_panel_open);
  EXPECT_FALSE(setFullscreenState(state, true, side_panel_open));

  EXPECT_TRUE(setFullscreenState(state, false, side_panel_open));
  EXPECT_FALSE(side_panel_open);
}

TEST(FullscreenOverlayControllerTest, AutoHidesAfter3SecondsInFullscreenAndRevealsOnPointer) {
  FullscreenOverlayState state;
  bool side_panel_open = true;
  setFullscreenState(state, true, side_panel_open);

  tickFullscreenAutoHide(state, 1.5f);
  EXPECT_TRUE(state.controls_visible);

  tickFullscreenAutoHide(state, 1.49f);
  EXPECT_TRUE(state.controls_visible);

  tickFullscreenAutoHide(state, 0.02f);
  EXPECT_FALSE(state.controls_visible);

  onPointerActivity(state);
  EXPECT_TRUE(state.controls_visible);
  EXPECT_FLOAT_EQ(state.idle_sec, 0.0f);
}

TEST(FullscreenOverlayControllerTest, IgnoresNonPositiveAndNonFiniteDeltaAndNeverHidesWindowed) {
  FullscreenOverlayState state;
  tickFullscreenAutoHide(state, 10.0f);
  EXPECT_TRUE(state.controls_visible);
  EXPECT_FLOAT_EQ(state.idle_sec, 0.0f);

  bool side_panel_open = true;
  setFullscreenState(state, true, side_panel_open);
  tickFullscreenAutoHide(state, 0.0f);
  tickFullscreenAutoHide(state, -2.0f);
  tickFullscreenAutoHide(state, std::numeric_limits<float>::quiet_NaN());
  tickFullscreenAutoHide(state, std::numeric_limits<float>::infinity());
  EXPECT_TRUE(state.controls_visible);
  EXPECT_FLOAT_EQ(state.idle_sec, 0.0f);
}

}  // namespace iptv::gui
