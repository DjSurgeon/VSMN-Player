#include <gtest/gtest.h>

#include "iptv/gui/keyboard_shortcuts.hpp"

namespace iptv::gui {

TEST(KeyboardShortcutsTest, SpaceTogglesPlayPauseAndIgnoresLoading) {
  PlayerState state;
  float mem = 1.0f;

  state.status = PlayerStatus::Playing;
  UiCommands cmd;
  EXPECT_TRUE(applyKeyboardShortcut(ShortcutKey::Space, state, 3, mem, cmd));
  EXPECT_TRUE(cmd.pause);
  EXPECT_FALSE(cmd.play);

  state.status = PlayerStatus::Paused;
  cmd = {};
  EXPECT_TRUE(applyKeyboardShortcut(ShortcutKey::Space, state, 3, mem, cmd));
  EXPECT_TRUE(cmd.play);
  EXPECT_FALSE(cmd.pause);

  state.status = PlayerStatus::Stopped;
  cmd = {};
  EXPECT_TRUE(applyKeyboardShortcut(ShortcutKey::Space, state, 3, mem, cmd));
  EXPECT_TRUE(cmd.play);

  state.status = PlayerStatus::Loading;
  cmd = {};
  EXPECT_FALSE(applyKeyboardShortcut(ShortcutKey::Space, state, 3, mem, cmd));
  EXPECT_TRUE(cmd.empty());
}

TEST(KeyboardShortcutsTest, MuteAndVolumeStepClampWithinUnitRange) {
  PlayerState state;
  state.volume = 0.50f;
  float mem = 0.50f;
  UiCommands cmd;

  EXPECT_TRUE(applyKeyboardShortcut(ShortcutKey::VolumeUp, state, 2, mem, cmd));
  ASSERT_TRUE(cmd.volume.has_value());
  EXPECT_NEAR(*cmd.volume, 0.55f, 1e-4f);

  state.volume = 0.02f;
  cmd = {};
  EXPECT_TRUE(applyKeyboardShortcut(ShortcutKey::VolumeDown, state, 2, mem, cmd));
  ASSERT_TRUE(cmd.volume.has_value());
  EXPECT_FLOAT_EQ(*cmd.volume, 0.0f);

  state.volume = 0.98f;
  cmd = {};
  EXPECT_TRUE(applyKeyboardShortcut(ShortcutKey::VolumeUp, state, 2, mem, cmd));
  ASSERT_TRUE(cmd.volume.has_value());
  EXPECT_FLOAT_EQ(*cmd.volume, 1.0f);

  state.volume = 0.70f;
  cmd = {};
  EXPECT_TRUE(applyKeyboardShortcut(ShortcutKey::Mute, state, 2, mem, cmd));
  ASSERT_TRUE(cmd.volume.has_value());
  EXPECT_FLOAT_EQ(*cmd.volume, 0.0f);

  state.volume = 0.0f;
  cmd = {};
  EXPECT_TRUE(applyKeyboardShortcut(ShortcutKey::Mute, state, 2, mem, cmd));
  ASSERT_TRUE(cmd.volume.has_value());
  EXPECT_FLOAT_EQ(*cmd.volume, 0.70f);
}

TEST(KeyboardShortcutsTest, ChannelNextAndPrevWrapAroundAndIgnoreSmallLists) {
  PlayerState state;
  float mem = 1.0f;
  UiCommands cmd;

  EXPECT_FALSE(applyKeyboardShortcut(ShortcutKey::ChannelNext, state, 0, mem, cmd));
  EXPECT_FALSE(applyKeyboardShortcut(ShortcutKey::ChannelPrev, state, 1, mem, cmd));
  EXPECT_TRUE(cmd.empty());

  state.current_channel_index = 2;
  EXPECT_TRUE(applyKeyboardShortcut(ShortcutKey::ChannelNext, state, 3, mem, cmd));
  ASSERT_TRUE(cmd.selected_channel.has_value());
  EXPECT_EQ(*cmd.selected_channel, 0u);

  state.current_channel_index = 0;
  cmd = {};
  EXPECT_TRUE(applyKeyboardShortcut(ShortcutKey::ChannelPrev, state, 3, mem, cmd));
  ASSERT_TRUE(cmd.selected_channel.has_value());
  EXPECT_EQ(*cmd.selected_channel, 2u);
}

}  // namespace iptv::gui
