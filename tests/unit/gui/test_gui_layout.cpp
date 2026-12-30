#include <gtest/gtest.h>

#include <utility>
#include <vector>

#include "iptv/gui/gui_layout.hpp"

namespace iptv::gui::test {

TEST(GuiLayoutTest, RegionsDoNotOverlapAcrossStandardResolutions) {
  const std::vector<std::pair<float, float>> resolutions = {
      {800.0f, 600.0f},
      {1280.0f, 720.0f},
      {1920.0f, 1080.0f},
  };
  for (const auto& [w, h] : resolutions) {
    const MainLayout layout = computeMainLayout(w, h);
    EXPECT_FLOAT_EQ(layout.video.x, 0.0f);
    EXPECT_FLOAT_EQ(layout.video.y, 0.0f);
    EXPECT_FLOAT_EQ(layout.video.width + layout.side_panel.width, w);
    EXPECT_FLOAT_EQ(layout.video.height + layout.bottom_bar.height, h);
    EXPECT_FLOAT_EQ(layout.side_panel.x, layout.video.width);
    EXPECT_FLOAT_EQ(layout.side_panel.y, 0.0f);
    EXPECT_FLOAT_EQ(layout.side_panel.height, layout.video.height);
    EXPECT_FLOAT_EQ(layout.bottom_bar.x, 0.0f);
    EXPECT_FLOAT_EQ(layout.bottom_bar.y, layout.video.height);
    EXPECT_FLOAT_EQ(layout.bottom_bar.width, w);
  }
}

TEST(GuiLayoutTest, CollapsedSidePanelGivesFullWidthToVideo) {
  LayoutConfig cfg{};
  cfg.side_panel_open = false;
  const MainLayout layout = computeMainLayout(1280.0f, 720.0f, cfg);
  EXPECT_FLOAT_EQ(layout.side_panel.width, 0.0f);
  EXPECT_FLOAT_EQ(layout.video.width, 1280.0f);
  EXPECT_FLOAT_EQ(layout.video.height + layout.bottom_bar.height, 720.0f);
}

TEST(GuiLayoutTest, SidePanelAndBottomBarClampOnSmallWindows) {
  LayoutConfig cfg{};
  cfg.side_panel_width = 500.0f;
  cfg.bottom_bar_height = 400.0f;
  const MainLayout layout = computeMainLayout(400.0f, 300.0f, cfg);
  EXPECT_LE(layout.side_panel.width, 400.0f * 0.40f + 0.01f);
  EXPECT_LE(layout.bottom_bar.height, 300.0f * 0.30f + 0.01f);
  EXPECT_GT(layout.video.width, 0.0f);
  EXPECT_GT(layout.video.height, 0.0f);
}

TEST(GuiLayoutTest, ZeroOrNegativeWindowDimensionsReturnZeroRectsSafely) {
  const MainLayout zero = computeMainLayout(0.0f, 0.0f);
  EXPECT_FLOAT_EQ(zero.video.width, 0.0f);
  EXPECT_FLOAT_EQ(zero.video.height, 0.0f);
  EXPECT_FLOAT_EQ(zero.side_panel.width, 0.0f);
  EXPECT_FLOAT_EQ(zero.bottom_bar.height, 0.0f);

  const MainLayout neg = computeMainLayout(-100.0f, -50.0f);
  EXPECT_FLOAT_EQ(neg.video.width, 0.0f);
  EXPECT_FLOAT_EQ(neg.video.height, 0.0f);
}

TEST(GuiLayoutTest, ClampSidePanelWidthEnforcesBoundsAndWindowRatio) {
  EXPECT_FLOAT_EQ(clampSidePanelWidth(100.0f, 1280.0f), 200.0f);
  EXPECT_FLOAT_EQ(clampSidePanelWidth(350.0f, 1280.0f), 350.0f);
  EXPECT_FLOAT_EQ(clampSidePanelWidth(800.0f, 1280.0f), 500.0f);
  EXPECT_FLOAT_EQ(clampSidePanelWidth(std::numeric_limits<float>::quiet_NaN(), 1280.0f), 300.0f);
  EXPECT_FLOAT_EQ(clampSidePanelWidth(450.0f, 600.0f), 360.0f);
}
}  // namespace iptv::gui::test
