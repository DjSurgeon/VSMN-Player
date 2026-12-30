#include <gtest/gtest.h>

#include "iptv/gui/ui_command_dispatcher.hpp"

namespace iptv::gui {

ChannelListState makeChannels() {
  ChannelListState list;
  list.channels.push_back(ChannelEntry{"Ch1", "https://ex/1.m3u8", "News"});
  list.channels.push_back(ChannelEntry{"Ch2", "https://ex/2.m3u8", "Sports"});
  return list;
}

TEST(UiCommandDispatcherTest, DispatchesClampedVolumeAndPlaylistUrlValidation) {
  ChannelListState channels = makeChannels();
  PlayerState state;
  PlaybackActionCallbacks callbacks;
  int volume_calls = 0;
  int playlist_calls = 0;
  float last_volume = 0.0f;
  std::string last_playlist;

  callbacks.on_volume = [&](float volume) {
    ++volume_calls;
    last_volume = volume;
  };
  callbacks.on_load_playlist = [&](const std::string& url) {
    ++playlist_calls;
    last_playlist = url;
  };

  UiCommands commands;
  commands.volume = 1.5f;
  commands.playlist_url = "  https://ex/list.m3u8 ";
  ChannelSwitchController switcher;
  dispatchUiCommands(commands, channels, switcher, state, callbacks);

  EXPECT_FLOAT_EQ(state.volume, 1.0f);
  EXPECT_EQ(volume_calls, 1);
  EXPECT_FLOAT_EQ(last_volume, 1.0f);
  EXPECT_EQ(playlist_calls, 1);
  EXPECT_EQ(last_playlist, "https://ex/list.m3u8");

  UiCommands invalid_commands;
  invalid_commands.playlist_url = "ftp://bad";
  dispatchUiCommands(invalid_commands, channels, switcher, state, callbacks);
  EXPECT_EQ(playlist_calls, 1);
  EXPECT_TRUE(state.last_error.has_value());
}

TEST(UiCommandDispatcherTest, DispatchesChannelSelectionThroughSwitchController) {
  ChannelListState channels = makeChannels();
  PlayerState state;
  PlaybackActionCallbacks callbacks;
  int switch_calls = 0;
  ChannelSwitchResult last_switch;

  callbacks.on_switch_channel = [&](const ChannelSwitchResult& result) {
    ++switch_calls;
    last_switch = result;
  };

  UiCommands commands;
  commands.selected_channel = 1;
  ChannelSwitchController switcher;
  dispatchUiCommands(commands, channels, switcher, state, callbacks);

  EXPECT_EQ(switch_calls, 1);
  EXPECT_EQ(last_switch.generation, 1u);
  EXPECT_EQ(last_switch.target_url, "https://ex/2.m3u8");
  EXPECT_EQ(state.status, PlayerStatus::Loading);

  dispatchUiCommands(commands, channels, switcher, state, callbacks);
  EXPECT_EQ(switch_calls, 1);
}

TEST(UiCommandDispatcherTest, DispatchesPlayPauseStopAndEnforcesPriorityOrder) {
  ChannelListState channels = makeChannels();
  PlayerState state;
  state.status = PlayerStatus::Playing;
  PlaybackActionCallbacks callbacks;
  int pause_calls = 0;
  int play_calls = 0;
  int stop_calls = 0;

  callbacks.on_pause = [&]() { ++pause_calls; };
  callbacks.on_play = [&]() { ++play_calls; };
  callbacks.on_stop = [&]() { ++stop_calls; };

  ChannelSwitchController switcher;

  UiCommands pause_commands;
  pause_commands.pause = true;
  dispatchUiCommands(pause_commands, channels, switcher, state, callbacks);
  EXPECT_EQ(state.status, PlayerStatus::Paused);
  EXPECT_EQ(pause_calls, 1);

  UiCommands play_commands;
  play_commands.play = true;
  dispatchUiCommands(play_commands, channels, switcher, state, callbacks);
  EXPECT_EQ(state.status, PlayerStatus::Playing);
  EXPECT_EQ(play_calls, 1);

  UiCommands all_commands;
  all_commands.play = true;
  all_commands.pause = true;
  all_commands.stop = true;
  dispatchUiCommands(all_commands, channels, switcher, state, callbacks);
  EXPECT_EQ(state.status, PlayerStatus::Stopped);
  EXPECT_EQ(stop_calls, 1);
  EXPECT_EQ(pause_calls, 1);
  EXPECT_EQ(play_calls, 1);
}

TEST(UiCommandDispatcherTest, HandlesNullCallbacksAndEmptyCommandsSafely) {
  ChannelListState channels = makeChannels();
  PlayerState state;
  PlaybackActionCallbacks callbacks;
  UiCommands commands;
  ChannelSwitchController switcher;

  dispatchUiCommands(commands, channels, switcher, state, callbacks);
  EXPECT_EQ(state.status, PlayerStatus::Idle);

  UiCommands volume_stop_commands;
  volume_stop_commands.volume = -0.5f;
  volume_stop_commands.stop = true;
  dispatchUiCommands(volume_stop_commands, channels, switcher, state, callbacks);
  EXPECT_FLOAT_EQ(state.volume, 0.0f);
  EXPECT_EQ(state.status, PlayerStatus::Stopped);
}

TEST(UiCommandDispatcherTest, PlayFromStoppedTransitionsToPlayingAndInvokesOnPlay) {
  ChannelListState channels;
  ChannelSwitchController switcher;
  PlayerState state;
  state.status = PlayerStatus::Stopped;

  int play_calls = 0;
  PlaybackActionCallbacks callbacks;
  callbacks.on_play = [&]() { ++play_calls; };

  UiCommands commands;
  commands.play = true;
  dispatchUiCommands(commands, channels, switcher, state, callbacks);

  EXPECT_EQ(state.status, PlayerStatus::Playing);
  EXPECT_EQ(play_calls, 1);
}

TEST(UiCommandDispatcherTest, DispatchesQualityAndAudioTrackSelectionCommands) {
  ChannelListState channels;
  ChannelSwitchController switcher;
  PlayerState state;

  int last_quality = -99;
  int last_audio = -99;
  PlaybackActionCallbacks callbacks;
  callbacks.on_select_quality = [&](int idx) { last_quality = idx; };
  callbacks.on_select_audio_track = [&](int idx) { last_audio = idx; };

  UiCommands cmd;
  cmd.selected_quality = 2;
  cmd.selected_audio_track = 1;
  dispatchUiCommands(cmd, channels, switcher, state, callbacks);
  EXPECT_EQ(state.active_quality_index, 2);
  EXPECT_EQ(state.active_audio_track_index, 1);
  EXPECT_EQ(last_quality, 2);
  EXPECT_EQ(last_audio, 1);

  UiCommands auto_and_invalid;
  auto_and_invalid.selected_quality = -1;
  auto_and_invalid.selected_audio_track = -1;
  dispatchUiCommands(auto_and_invalid, channels, switcher, state, callbacks);
  EXPECT_EQ(state.active_quality_index, -1);
  EXPECT_EQ(last_quality, -1);
  EXPECT_EQ(state.active_audio_track_index, 1);
  EXPECT_EQ(last_audio, 1);
}

}  // namespace iptv::gui
