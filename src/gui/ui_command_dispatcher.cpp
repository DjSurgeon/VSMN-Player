#include "iptv/gui/ui_command_dispatcher.hpp"

#include "iptv/gui/playback_controls_bar.hpp"
#include "iptv/gui/playlist_url_input.hpp"

namespace iptv::gui {

void dispatchUiCommands(const UiCommands& commands, const ChannelListState& channels,
                        ChannelSwitchController& switcher, PlayerState& state,
                        const PlaybackActionCallbacks& callbacks) {
  if (commands.volume.has_value()) {
    const float clamped = clampVolume(*commands.volume);
    state.volume = clamped;
    if (callbacks.on_volume) {
      callbacks.on_volume(clamped);
    }
  }
  if (commands.playlist_url.has_value()) {
    const auto res = validatePlaylistUrlInput(*commands.playlist_url);
    if (res.valid) {
      state.last_error.reset();
      if (callbacks.on_load_playlist) {
        callbacks.on_load_playlist(res.normalized_url);
      }
    } else {
      state.last_error = res.error_message;
    }
  }
  if (commands.selected_channel.has_value()) {
    const auto sw = switcher.requestSwitch(*commands.selected_channel, channels, state);
    if (sw.switched && callbacks.on_switch_channel) {
      callbacks.on_switch_channel(sw);
    }
  }
  if (commands.selected_quality.has_value()) {
    state.active_quality_index = *commands.selected_quality;
    if (callbacks.on_select_quality) {
      callbacks.on_select_quality(*commands.selected_quality);
    }
  }
  if (commands.selected_audio_track.has_value() && *commands.selected_audio_track >= 0) {
    state.active_audio_track_index = *commands.selected_audio_track;
    if (callbacks.on_select_audio_track) {
      callbacks.on_select_audio_track(*commands.selected_audio_track);
    }
  }
  if (commands.reconnect) {
    if (state.current_channel_index.has_value()) {
      switcher.requestStop(state);
      const auto sw = switcher.requestSwitch(*state.current_channel_index, channels, state);
      if (sw.switched && callbacks.on_switch_channel) {
        callbacks.on_switch_channel(sw);
      }
    } else if (callbacks.on_reconnect) {
      callbacks.on_reconnect();
    }
    return;
  }

  // Lifecycle priority (stop > pause > play)
  if (commands.stop) {
    switcher.requestStop(state);
    if (callbacks.on_stop) {
      callbacks.on_stop();
    }
  } else if (commands.pause) {
    if (state.status == PlayerStatus::Playing) {
      state.status = PlayerStatus::Paused;
      if (callbacks.on_pause) {
        callbacks.on_pause();
      }
    }
  } else if (commands.play) {
    if (state.status == PlayerStatus::Paused) {
      state.status = PlayerStatus::Playing;
      if (callbacks.on_play) {
        callbacks.on_play();
      }
    } else if (state.current_channel_index.has_value()) {
      const auto sw = switcher.requestSwitch(*state.current_channel_index, channels, state);
      if (sw.switched && callbacks.on_switch_channel) {
        callbacks.on_switch_channel(sw);
      }
    } else {
      state.status = PlayerStatus::Playing;
      if (callbacks.on_play) {
        callbacks.on_play();
      }
    }
  }
}

}  // namespace iptv::gui
