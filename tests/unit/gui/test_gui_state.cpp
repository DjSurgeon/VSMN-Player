#include <gtest/gtest.h>

#include <type_traits>

#include "iptv/gui/channel_list_state.hpp"
#include "iptv/gui/player_state.hpp"
#include "iptv/gui/ui_commands.hpp"

namespace iptv::gui::test {

TEST(GuiStateTest, DefaultPlayerStateIsIdleWithBoundedDefaults) {
  PlayerState state;
  EXPECT_EQ(state.status, PlayerStatus::Idle);
  EXPECT_FALSE(state.current_channel_index.has_value());
  EXPECT_FLOAT_EQ(state.volume, 1.0f);
  EXPECT_DOUBLE_EQ(state.fps, 0.0);
  EXPECT_EQ(state.sync_error_ms, 0);
  EXPECT_EQ(state.underruns, 0u);
  EXPECT_EQ(state.dropped_bytes, 0u);
  EXPECT_FALSE(state.last_error.has_value());
}

TEST(GuiStateTest, PlayerStatusTransitionTableEnforcesValidPaths) {
  EXPECT_TRUE(canTransition(PlayerStatus::Idle, PlayerStatus::Loading));
  EXPECT_TRUE(canTransition(PlayerStatus::Loading, PlayerStatus::Playing));
  EXPECT_TRUE(canTransition(PlayerStatus::Playing, PlayerStatus::Paused));
  EXPECT_TRUE(canTransition(PlayerStatus::Paused, PlayerStatus::Playing));
  EXPECT_TRUE(canTransition(PlayerStatus::Playing, PlayerStatus::Stopped));
  EXPECT_TRUE(canTransition(PlayerStatus::Paused, PlayerStatus::Stopped));
  EXPECT_TRUE(canTransition(PlayerStatus::Stopped, PlayerStatus::Loading));
  EXPECT_TRUE(canTransition(PlayerStatus::Error, PlayerStatus::Loading));
  EXPECT_TRUE(canTransition(PlayerStatus::Error, PlayerStatus::Idle));

  EXPECT_TRUE(canTransition(PlayerStatus::Idle, PlayerStatus::Error));
  EXPECT_TRUE(canTransition(PlayerStatus::Loading, PlayerStatus::Error));
  EXPECT_TRUE(canTransition(PlayerStatus::Playing, PlayerStatus::Error));

  EXPECT_FALSE(canTransition(PlayerStatus::Idle, PlayerStatus::Paused));
  EXPECT_FALSE(canTransition(PlayerStatus::Idle, PlayerStatus::Playing));
  EXPECT_FALSE(canTransition(PlayerStatus::Stopped, PlayerStatus::Paused));
  EXPECT_FALSE(canTransition(PlayerStatus::Error, PlayerStatus::Playing));
}

TEST(GuiStateTest, ChannelListStateDefaultsAndMoveSemantics) {
  EXPECT_TRUE(std::is_move_constructible_v<ChannelListState>);
  EXPECT_TRUE(std::is_move_assignable_v<ChannelListState>);

  ChannelListState list;
  EXPECT_TRUE(list.channels.empty());
  EXPECT_FALSE(list.loading);
  EXPECT_TRUE(list.filter.empty());

  list.channels.push_back(ChannelEntry{"La 1", "https://example.com/la1.m3u8", "Spain"});
  ChannelListState moved = std::move(list);
  ASSERT_EQ(moved.channels.size(), 1u);
  EXPECT_EQ(moved.channels[0].name, "La 1");
}

TEST(GuiStateTest, UiCommandsEmptyReflectsEveryIntentField) {
  UiCommands cmd;
  EXPECT_TRUE(cmd.empty());

  cmd.play = true;
  EXPECT_FALSE(cmd.empty());
  cmd = {};
  cmd.pause = true;
  EXPECT_FALSE(cmd.empty());
  cmd = {};
  cmd.stop = true;
  EXPECT_FALSE(cmd.empty());
  cmd = {};
  cmd.volume = 0.5f;
  EXPECT_FALSE(cmd.empty());
  cmd = {};
  cmd.selected_channel = 2u;
  EXPECT_FALSE(cmd.empty());
  cmd = {};
  cmd.playlist_url = "https://example.com/live.m3u8";
  EXPECT_FALSE(cmd.empty());
}

}  // namespace iptv::gui::test
