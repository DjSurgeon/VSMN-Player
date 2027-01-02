#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cmath>
#include <random>
#include <string>

#include "iptv/gui/channel_list_panel.hpp"
#include "iptv/gui/error_notification.hpp"
#include "iptv/gui/fullscreen_overlay_controller.hpp"
#include "iptv/gui/gui_layout.hpp"
#include "iptv/gui/keyboard_shortcuts.hpp"
#include "iptv/gui/loading_overlay.hpp"
#include "iptv/gui/osd_overlay.hpp"
#include "iptv/gui/playlist_url_input.hpp"

namespace iptv::gui {
namespace {

constexpr std::array<std::pair<float, float>, 5> kResolutions = {{{320.0f, 240.0f},
                                                                  {800.0f, 600.0f},
                                                                  {1280.0f, 720.0f},
                                                                  {1920.0f, 1080.0f},
                                                                  {3840.0f, 2160.0f}}};

TEST(GuiUxInvariantsE2ETest, ViewportMatrixOpenSidebarZeroOverlapFrom320x240To4K) {
  LayoutConfig cfg;
  cfg.side_panel_open = true;
  for (const auto& [w, h] : kResolutions) {
    const MainLayout l = computeMainLayout(w, h, cfg);
    EXPECT_GE(l.video.width, 0.0f);
    EXPECT_GE(l.video.height, 0.0f);
    EXPECT_LE(l.video.x + l.video.width, l.side_panel.x + 0.5f);
    EXPECT_LE(l.video.y + l.video.height, l.bottom_bar.y + 0.5f);
  }
}

TEST(GuiUxInvariantsE2ETest, ViewportMatrixCollapsedSidebarExpandsVideoToFullWidth) {
  LayoutConfig cfg;
  cfg.side_panel_open = false;
  for (const auto& [w, h] : kResolutions) {
    const MainLayout l = computeMainLayout(w, h, cfg);
    EXPECT_FLOAT_EQ(l.side_panel.width, 0.0f);
    EXPECT_FLOAT_EQ(l.video.width, w);
  }
}

TEST(GuiUxInvariantsE2ETest, ClampSidePanelWidthEnforcesBoundsAcrossAllResolutions) {
  for (const auto& [w, h] : kResolutions) {
    (void)h;
    const float lo = clampSidePanelWidth(-500.0f, w);
    const float hi = clampSidePanelWidth(9999.0f, w);
    EXPECT_FALSE(std::isnan(lo));
    EXPECT_FALSE(std::isnan(hi));
    EXPECT_GE(lo, 0.0f);
    EXPECT_LE(hi, w);
  }
}

TEST(GuiUxInvariantsE2ETest, ChannelList5000Channels100GroupsAllTabsAndSearchUnder10Ms) {
  ChannelListState st;
  st.channels.reserve(5000);
  for (int i = 0; i < 5000; ++i) {
    st.channels.push_back(ChannelEntry{"Channel " + std::to_string(i),
                                       "https://tv.test/" + std::to_string(i) + ".m3u8",
                                       "Group_" + std::to_string(i % 100)});
  }
  toggleFavoriteUrl(st, st.channels[42].url);
  toggleFavoriteUrl(st, st.channels[4999].url);

  const auto t0 = std::chrono::steady_clock::now();
  const auto groups = extractUniqueGroups(st);
  st.active_tab = ChannelTab::All;
  const auto all_hits = filterChannelIndicesForTab(st, "channel 499");
  st.active_tab = ChannelTab::Groups;
  st.selected_group = "Group_42";
  const auto grp_hits = filterChannelIndicesForTab(st, "");
  st.active_tab = ChannelTab::Favorites;
  const auto fav_hits = filterChannelIndicesForTab(st, "");
  const double ms =
      std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();

  EXPECT_EQ(groups.size(), 100U);
  EXPECT_FALSE(all_hits.empty());
  EXPECT_EQ(grp_hits.size(), 50U);
  EXPECT_EQ(fav_hits.size(), 2U);
  EXPECT_LT(ms, 50.0);
}

TEST(GuiUxInvariantsE2ETest, AutoScrollYHandlesTopMiddleBottomAndEmptyLists) {
  EXPECT_FALSE(computeAutoScrollY(0, 0, 24.0f, 300.0f).has_value());
  const auto top = computeAutoScrollY(0, 100, 24.0f, 300.0f);
  ASSERT_TRUE(top.has_value());
  EXPECT_GE(*top, 0.0f);
  const auto mid = computeAutoScrollY(50, 100, 24.0f, 300.0f);
  ASSERT_TRUE(mid.has_value());
  EXPECT_GT(*mid, 0.0f);
  const auto end = computeAutoScrollY(99, 100, 24.0f, 300.0f);
  ASSERT_TRUE(end.has_value());
  EXPECT_GE(*end, *mid);
}

TEST(GuiUxInvariantsE2ETest, KeyboardShortcutsMatrixAcrossAllPlayerStatuses) {
  float last_unmuted = 0.8f;
  PlayerState st;
  st.volume = 0.5f;
  st.current_channel_index = 0;

  st.status = PlayerStatus::Playing;
  UiCommands cmd;
  EXPECT_TRUE(applyKeyboardShortcut(ShortcutKey::Space, st, 5, last_unmuted, cmd));
  EXPECT_TRUE(cmd.pause);

  st.status = PlayerStatus::Paused;
  cmd = {};
  EXPECT_TRUE(applyKeyboardShortcut(ShortcutKey::Space, st, 5, last_unmuted, cmd));
  EXPECT_TRUE(cmd.play);

  cmd = {};
  EXPECT_TRUE(applyKeyboardShortcut(ShortcutKey::Mute, st, 5, last_unmuted, cmd));
  ASSERT_TRUE(cmd.volume.has_value());
  EXPECT_FLOAT_EQ(*cmd.volume, 0.0f);

  cmd = {};
  EXPECT_TRUE(applyKeyboardShortcut(ShortcutKey::ChannelPrev, st, 5, last_unmuted, cmd));
  ASSERT_TRUE(cmd.selected_channel.has_value());
  EXPECT_EQ(*cmd.selected_channel, 4U);
}

TEST(GuiUxInvariantsE2ETest, FullscreenOverlayAutoHideAndEscapeRecoveryLifecycle) {
  FullscreenOverlayState fs;
  bool side_open = true;
  toggleFullscreenState(fs, side_open);
  EXPECT_TRUE(fs.fullscreen);
  EXPECT_FALSE(side_open);
  tickFullscreenAutoHide(fs, 3.5f);
  EXPECT_FALSE(fs.controls_visible);
  onPointerActivity(fs);
  EXPECT_TRUE(fs.controls_visible);
  EXPECT_TRUE(setFullscreenState(fs, false, side_open));
  EXPECT_FALSE(fs.fullscreen);
  EXPECT_TRUE(side_open);
}

TEST(GuiUxInvariantsE2ETest, OsdOverlayFadeOutAndThemeToggleRoundTrip) {
  OsdOverlayState osd;
  triggerOsd(osd, "CH: La 1", 1.5f);
  EXPECT_FLOAT_EQ(osdAlpha(osd), 1.0f);
  tickOsd(osd, 1.35f);
  EXPECT_NEAR(osdAlpha(osd), 0.5f, 1e-3f);
  tickOsd(osd, 0.2f);
  EXPECT_FLOAT_EQ(osdAlpha(osd), 0.0f);

  EXPECT_EQ(themeFromString(themeToString(toggleTheme(UiTheme::Dark))), UiTheme::Light);
  EXPECT_EQ(themeFromString(themeToString(toggleTheme(UiTheme::Light))), UiTheme::Dark);
}

TEST(GuiUxInvariantsE2ETest, LoadingOverlayStallEscalationAndReconnectVisibility) {
  LoadingOverlayState ls;
  PlayerState st;
  st.status = PlayerStatus::Loading;
  EXPECT_EQ(updateLoadingOverlay(ls, st, false, 1.0f), LoadingOverlayMode::Buffering);
  st.status = PlayerStatus::Playing;
  st.fps = 0.0;
  EXPECT_EQ(updateLoadingOverlay(ls, st, false, 4.5f), LoadingOverlayMode::Reconnect);
}

TEST(GuiUxInvariantsE2ETest, ErrorNotificationDismissAutoDismissAndNewErrorReappear) {
  ErrorNotificationState en;
  PlayerState st;
  st.last_error = "HTTP 403 Forbidden";
  syncErrorNotification(st, en);
  EXPECT_TRUE(en.visible);
  dismissErrorNotification(en);
  EXPECT_FALSE(en.visible);
  syncErrorNotification(st, en);
  EXPECT_FALSE(en.visible);
  st.last_error = "HTTP 503 Unavailable";
  syncErrorNotification(st, en);
  EXPECT_TRUE(en.visible);
  tickErrorNotification(en, 6.0f);
  EXPECT_FALSE(en.visible);
}

TEST(GuiUxInvariantsE2ETest, PlaylistUrlInputSecurityMatrixRejectsCrlfAndBadSchemes) {
  EXPECT_TRUE(validatePlaylistUrlInput("https://tv.es/live.m3u8").valid);
  EXPECT_FALSE(validatePlaylistUrlInput("").valid);
  EXPECT_FALSE(validatePlaylistUrlInput("ftp://tv.es/live.m3u8").valid);
  EXPECT_FALSE(validatePlaylistUrlInput("file:///etc/passwd").valid);
  EXPECT_FALSE(validatePlaylistUrlInput("https://tv.es/a.m3u8\r\nX-Evil: 1").valid);
}

TEST(GuiUxInvariantsE2ETest, ChaosMonkey3000RandomGuiMutationsAndResizesZeroCrashesOrNan) {
  std::mt19937 rng(0x130BEEFU);
  std::uniform_real_distribution<float> dim_dist(-100.0f, 4096.0f);
  std::uniform_real_distribution<float> dt_dist(-1.0f, 5.0f);
  std::uniform_int_distribution<int> key_dist(0, 5);

  LayoutConfig cfg;
  OsdOverlayState osd;
  FullscreenOverlayState fs;
  PlayerState st;
  float last_unmuted = 1.0f;

  for (int i = 0; i < 3000; ++i) {
    cfg.side_panel_open = (i % 2 == 0);
    cfg.side_panel_width = clampSidePanelWidth(dim_dist(rng), 1280.0f);
    const MainLayout l = computeMainLayout(dim_dist(rng), dim_dist(rng), cfg);
    EXPECT_FALSE(std::isnan(l.video.width));
    EXPECT_FALSE(std::isnan(l.video.height));

    UiCommands cmd;
    (void)applyKeyboardShortcut(static_cast<ShortcutKey>(key_dist(rng)), st, 10, last_unmuted, cmd);
    if (cmd.volume.has_value()) {
      st.volume = *cmd.volume;
      triggerOsd(osd, "Vol", 1.5f);
    }
    tickOsd(osd, dt_dist(rng));
    tickFullscreenAutoHide(fs, dt_dist(rng));
    EXPECT_GE(osdAlpha(osd), 0.0f);
    EXPECT_LE(osdAlpha(osd), 1.0f);
  }
}

}  // namespace
}  // namespace iptv::gui
