#pragma once
#include <functional>
#include <string>

#include "iptv/gui/channel_list_state.hpp"
#include "iptv/gui/channel_switch_controller.hpp"
#include "iptv/gui/player_state.hpp"
#include "iptv/gui/ui_commands.hpp"

namespace iptv::gui {

/**
 * @brief Callbacks triggered by UI command dispatching.
 */
struct PlaybackActionCallbacks {
  /**
   * @brief Called when volume changes.
   * @param volume Clamped volume value in [0, 1].
   */
  std::function<void(float)> on_volume;
  /**
   * @brief Called when a playlist is loaded.
   * @param normalized_url Validated and normalized playlist URL.
   */
  std::function<void(const std::string&)> on_load_playlist;
  /**
   * @brief Called when a channel switch result is available.
   * @param result Outcome of the channel switch request.
   */
  std::function<void(const ChannelSwitchResult&)> on_switch_channel;
  /**
   * @brief Called to stop playback.
   */
  std::function<void()> on_stop;
  /**
   * @brief Called to pause playback.
   */
  std::function<void()> on_pause;
  /**
   * @brief Called to play media.
   */
  std::function<void()> on_play;
};

/**
 * @brief Dispatches UI commands to the underlying player and channel switch controller.
 * @param commands The UI commands to process.
 * @param channels Current channel list state.
 * @param switcher Channel switch controller.
 * @param state Player state.
 * @param callbacks Playback action callbacks.
 */
void dispatchUiCommands(const UiCommands& commands, const ChannelListState& channels,
                        ChannelSwitchController& switcher, PlayerState& state,
                        const PlaybackActionCallbacks& callbacks);

}  // namespace iptv::gui
