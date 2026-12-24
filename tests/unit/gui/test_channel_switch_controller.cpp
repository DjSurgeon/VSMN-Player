#include <gtest/gtest.h>

#include "iptv/gui/channel_switch_controller.hpp"

namespace iptv::gui {

ChannelListState makeSampleList() {
  ChannelListState list;
  list.channels.push_back(ChannelEntry{"Ch1", "https://a/1.m3u8", "News"});
  list.channels.push_back(ChannelEntry{"Ch2", "https://a/2.m3u8", "Sports"});
  list.channels.push_back(ChannelEntry{"Ch3", "https://a/3.m3u8", "Movies"});
  return list;
}

TEST(ChannelSwitchControllerTest, ValidSwitchUpdatesStateAndAdvancesGeneration) {
  PlayerState state;
  state.last_error = "old error";
  ChannelSwitchController ctrl;
  auto list = makeSampleList();
  auto res = ctrl.requestSwitch(0, list, state);
  EXPECT_TRUE(res.switched);
  EXPECT_EQ(res.generation, 1);
  EXPECT_EQ(res.target_url, "https://a/1.m3u8");
  EXPECT_EQ(state.current_channel_index, 0);
  EXPECT_EQ(state.status, PlayerStatus::Loading);
  EXPECT_FALSE(state.last_error.has_value());
  EXPECT_EQ(ctrl.currentGeneration(), 1);
}

TEST(ChannelSwitchControllerTest, SameChannelNoOpWhenPlayingOrLoadingButReloadsWhenStoppedOrError) {
  PlayerState state;
  ChannelSwitchController ctrl;
  auto list = makeSampleList();
  auto first = ctrl.requestSwitch(0, list, state);
  EXPECT_TRUE(first.switched);
  auto second = ctrl.requestSwitch(0, list, state);
  EXPECT_FALSE(second.switched);
  EXPECT_EQ(ctrl.currentGeneration(), 1);
  EXPECT_TRUE(ctrl.markPlaying(1, state));
  auto third = ctrl.requestSwitch(0, list, state);
  EXPECT_FALSE(third.switched);
  EXPECT_EQ(ctrl.currentGeneration(), 1);
  ctrl.requestStop(state);
  EXPECT_EQ(state.status, PlayerStatus::Stopped);
  auto fourth = ctrl.requestSwitch(0, list, state);
  EXPECT_TRUE(fourth.switched);
  EXPECT_EQ(state.status, PlayerStatus::Loading);
  EXPECT_TRUE(ctrl.markError(ctrl.currentGeneration(), "timeout", state));
  auto fifth = ctrl.requestSwitch(0, list, state);
  EXPECT_TRUE(fifth.switched);
  EXPECT_FALSE(state.last_error.has_value());
}

TEST(ChannelSwitchControllerTest, RapidZappingDiscardsStaleGenerationCallbacks) {
  PlayerState state;
  ChannelSwitchController ctrl;
  auto list = makeSampleList();
  auto r0 = ctrl.requestSwitch(0, list, state);
  auto r1 = ctrl.requestSwitch(1, list, state);
  auto r2 = ctrl.requestSwitch(2, list, state);
  EXPECT_EQ(r0.generation, 1);
  EXPECT_EQ(r1.generation, 2);
  EXPECT_EQ(r2.generation, 3);
  EXPECT_FALSE(ctrl.isCurrentGeneration(1));
  EXPECT_FALSE(ctrl.markPlaying(1, state));
  EXPECT_FALSE(ctrl.markError(2, "stale err", state));
  EXPECT_EQ(state.status, PlayerStatus::Loading);
  EXPECT_FALSE(state.last_error.has_value());
  EXPECT_TRUE(ctrl.markPlaying(3, state));
  EXPECT_EQ(state.status, PlayerStatus::Playing);
}

TEST(ChannelSwitchControllerTest, InvalidIndexEmptyUrlAndStopInvalidateInFlightSession) {
  PlayerState state;
  ChannelSwitchController ctrl;
  auto list = makeSampleList();
  auto listEmpty = makeSampleList();
  listEmpty.channels[0].url = "";
  auto res99 = ctrl.requestSwitch(99, list, state);
  EXPECT_FALSE(res99.switched);
  EXPECT_EQ(ctrl.currentGeneration(), 0);
  auto resEmpty = ctrl.requestSwitch(0, listEmpty, state);
  EXPECT_FALSE(resEmpty.switched);
  EXPECT_EQ(ctrl.currentGeneration(), 0);
  auto res0 = ctrl.requestSwitch(0, list, state);
  EXPECT_TRUE(res0.switched);
  EXPECT_EQ(res0.generation, 1);
  ctrl.requestStop(state);
  EXPECT_EQ(state.status, PlayerStatus::Stopped);
  EXPECT_EQ(ctrl.currentGeneration(), 2);
  EXPECT_FALSE(ctrl.markPlaying(1, state));
}

}  // namespace iptv::gui
