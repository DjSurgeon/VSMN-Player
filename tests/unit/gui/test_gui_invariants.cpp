#include <gtest/gtest.h>

#include <array>
#include <optional>

#include "iptv/gui/gui_layout.hpp"
#include "iptv/gui/player_state.hpp"
#include "iptv/gui/ui_commands.hpp"

namespace iptv::gui {

bool rectsOverlap(const LayoutRect& a, const LayoutRect& b) {
  if (a.width <= 0.0f || a.height <= 0.0f || b.width <= 0.0f || b.height <= 0.0f)
    return false;
  return (a.x < b.x + b.width) && (a.x + a.width > b.x) && (a.y < b.y + b.height) &&
         (a.y + a.height > b.y);
}


TEST(GuiInvariantsTest, Exhaustive6x6PlayerStatusTransitionMatrix) {
  using namespace iptv::gui;
  constexpr auto expected = [](PlayerStatus from, PlayerStatus to) -> bool {
    if (from == to)
      return true;
    if (to == PlayerStatus::Error)
      return true;
    switch (from) {
      case PlayerStatus::Idle:
        return to == PlayerStatus::Loading;
      case PlayerStatus::Loading:
        return to == PlayerStatus::Playing || to == PlayerStatus::Stopped ||
               to == PlayerStatus::Idle;
      case PlayerStatus::Playing:
        return to == PlayerStatus::Paused || to == PlayerStatus::Stopped ||
               to == PlayerStatus::Loading;
      case PlayerStatus::Paused:
        return to == PlayerStatus::Playing || to == PlayerStatus::Stopped ||
               to == PlayerStatus::Loading;
      case PlayerStatus::Stopped:
        return to == PlayerStatus::Loading || to == PlayerStatus::Idle;
      case PlayerStatus::Error:
        return to == PlayerStatus::Loading || to == PlayerStatus::Idle;
      default:
        return false;
    }
  };
  std::array<PlayerStatus, 6> statuses = {PlayerStatus::Idle,    PlayerStatus::Loading,
                                          PlayerStatus::Playing, PlayerStatus::Paused,
                                          PlayerStatus::Stopped, PlayerStatus::Error};
  for (auto from : statuses) {
    for (auto to : statuses) {
      EXPECT_EQ(canTransition(from, to), expected(from, to));
    }
  }
}

struct ResolutionCase {
  float width;
  float height;
  bool side_panel_open;
};

class LayoutResolutionParamTest : public ::testing::TestWithParam<ResolutionCase> {};

TEST_P(LayoutResolutionParamTest, LayoutNonOverlapAcrossStandardResolutions) {
  auto [width, height, side_panel_open] = GetParam();
  LayoutConfig config{side_panel_open ? 500.0f : 0.0f, 200.0f, side_panel_open};
  auto layout = computeMainLayout(width, height, config);

  EXPECT_GE(layout.video.width, 0.0f);
  EXPECT_GE(layout.video.height, 0.0f);
  EXPECT_GE(layout.side_panel.width, 0.0f);
  EXPECT_GE(layout.side_panel.height, 0.0f);
  EXPECT_GE(layout.bottom_bar.width, 0.0f);
  EXPECT_GE(layout.bottom_bar.height, 0.0f);

  EXPECT_FLOAT_EQ(layout.video.width + layout.side_panel.width, width);
  EXPECT_FLOAT_EQ(layout.bottom_bar.width, width);
  EXPECT_FLOAT_EQ(layout.video.height + layout.bottom_bar.height, height);

  EXPECT_FALSE(rectsOverlap(layout.video, layout.side_panel));
  EXPECT_FALSE(rectsOverlap(layout.video, layout.bottom_bar));
  EXPECT_FALSE(rectsOverlap(layout.side_panel, layout.bottom_bar));
}

INSTANTIATE_TEST_SUITE_P(
    LayoutResolutionParamTestInstantiation, LayoutResolutionParamTest,
    testing::Values(ResolutionCase{800.0f, 600.0f, true}, ResolutionCase{800.0f, 600.0f, false},
                    ResolutionCase{1280.0f, 720.0f, true}, ResolutionCase{1280.0f, 720.0f, false},
                    ResolutionCase{1920.0f, 1080.0f, true}, ResolutionCase{1920.0f, 1080.0f, false},
                    ResolutionCase{3840.0f, 2160.0f, true},
                    ResolutionCase{3840.0f, 2160.0f, false}));

TEST(GuiInvariantsTest, LayoutHandlesExtremeAndDegenerateViewports) {
  float side_panel_width = 500.0f;
  float bottom_bar_height = 200.0f;
  std::array<std::pair<float, float>, 3> viewports = {
      {{0.0f, 0.0f}, {-100.0f, -50.0f}, {100.0f, 100.0f}}};
  for (auto [width, height] : viewports) {
    LayoutConfig config{side_panel_width, bottom_bar_height, true};
    auto layout = computeMainLayout(width, height, config);
    EXPECT_GE(layout.video.width, 0.0f);
    EXPECT_GE(layout.video.height, 0.0f);
    EXPECT_GE(layout.side_panel.width, 0.0f);
    EXPECT_GE(layout.side_panel.height, 0.0f);
    EXPECT_GE(layout.bottom_bar.width, 0.0f);
    EXPECT_GE(layout.bottom_bar.height, 0.0f);
    EXPECT_FALSE(rectsOverlap(layout.video, layout.side_panel));
    EXPECT_FALSE(rectsOverlap(layout.video, layout.bottom_bar));
    EXPECT_FALSE(rectsOverlap(layout.side_panel, layout.bottom_bar));
  }
}

TEST(GuiInvariantsTest, UiCommandsEmptyInvariantAcrossAllFields) {
  UiCommands c;
  EXPECT_TRUE(c.empty());

  c.play = true;
  EXPECT_FALSE(c.empty());

  c.pause = true;
  EXPECT_FALSE(c.empty());

  c.stop = true;
  EXPECT_FALSE(c.empty());

  c.volume = 0.5f;
  EXPECT_FALSE(c.empty());

  c.selected_channel = 0;
  EXPECT_FALSE(c.empty());

  c.playlist_url = "some_url";
  EXPECT_FALSE(c.empty());

  UiCommands toggle_only;
  toggle_only.toggle_side_panel = true;
  EXPECT_FALSE(toggle_only.empty());

  UiCommands quality_only;
  quality_only.selected_quality = 0;
  EXPECT_FALSE(quality_only.empty());

  UiCommands audio_only;
  audio_only.selected_audio_track = 1;
  EXPECT_FALSE(audio_only.empty());
}
}  // namespace iptv::gui
