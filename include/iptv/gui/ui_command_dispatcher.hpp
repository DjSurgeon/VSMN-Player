#pragma once

#include <functional>
#include <string>

#include "iptv/gui/channel_list_state.hpp"
#include "iptv/gui/channel_switch_controller.hpp"
#include "iptv/gui/player_state.hpp"
#include "iptv/gui/ui_commands.hpp"

namespace iptv::gui {

/** @brief Pipeline-side callbacks invoked by dispatchUiCommands when user intent is validated. */
struct PlaybackActionCallbacks {
  std::function<void(float)> on_volume;                               ///< Clamped volume [0, 1].
  std::function<void(const std::string&)> on_load_playlist;           ///< Normalized playlist URL.
  std::function<void(const ChannelSwitchResult&)> on_switch_channel;  ///< Validated channel switch.
  std::function<void()> on_stop;                                      ///< Stop active playback.
  std::function<void()> on_pause;                                     ///< Pause active playback.
  std::function<void()> on_play;                                      ///< Play/resume playback.
  std::function<void(int)> on_select_quality;                         ///< Quality index (-1=Auto).
  std::function<void(int)> on_select_audio_track;                     ///< Audio rendition index.
  std::function<void()> on_reconnect;                                 ///< Manual stream reconnect.
};

/** @brief Dispatches a frame's UiCommands into PlayerState, ChannelSwitchController, and callbacks.
 */
void dispatchUiCommands(const UiCommands& commands, const ChannelListState& channels,
                        ChannelSwitchController& switcher, PlayerState& state,
                        const PlaybackActionCallbacks& callbacks);

}  // namespace iptv::gui
