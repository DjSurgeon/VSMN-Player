#include <gtest/gtest.h>

#include "iptv/gui/osd_overlay.hpp"

namespace iptv::gui {
namespace {

TEST(OsdOverlayTest, TriggerTickAndFadeOutAlphaLifecycle) {
  OsdOverlayState state;
  EXPECT_FLOAT_EQ(osdAlpha(state), 0.0f);

  triggerOsd(state, "Volume: 75%", 1.5f);
  EXPECT_EQ(state.text, "Volume: 75%");
  EXPECT_FLOAT_EQ(osdAlpha(state), 1.0f);

  tickOsd(state, -0.5f);
  EXPECT_FLOAT_EQ(state.remaining_sec, 1.5f);

  tickOsd(state, 1.2f);
  EXPECT_FLOAT_EQ(osdAlpha(state), 1.0f);

  tickOsd(state, 0.15f);
  EXPECT_NEAR(osdAlpha(state), 0.5f, 1e-4f);

  tickOsd(state, 0.5f);
  EXPECT_FLOAT_EQ(state.remaining_sec, 0.0f);
  EXPECT_FLOAT_EQ(osdAlpha(state), 0.0f);
}

TEST(OsdOverlayTest, ThemeEnumStringRoundTripAndToggle) {
  EXPECT_EQ(themeToString(UiTheme::Dark), "dark");
  EXPECT_EQ(themeToString(UiTheme::Light), "light");
  EXPECT_EQ(themeFromString("light"), UiTheme::Light);
  EXPECT_EQ(themeFromString("dark"), UiTheme::Dark);
  EXPECT_EQ(themeFromString("unknown"), UiTheme::Dark);
  EXPECT_EQ(toggleTheme(UiTheme::Dark), UiTheme::Light);
  EXPECT_EQ(toggleTheme(UiTheme::Light), UiTheme::Dark);
}

}  // namespace
}  // namespace iptv::gui
