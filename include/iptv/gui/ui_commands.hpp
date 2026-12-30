#pragma once

#include <cstddef>
#include <optional>
#include <string>

namespace iptv::gui {

/** @brief User intent emitted by a single GUI frame; never mutates pipeline internals directly. */
struct UiCommands {
  bool play{false};                         ///< User requested play/resume.
  bool pause{false};                        ///< User requested pause.
  bool stop{false};                         ///< User requested stop.
  bool toggle_side_panel{false};            ///< User requested toggling the channels side panel.
  bool reconnect{false};                    ///< User requested manual stream reconnect.
  bool toggle_theme{false};                 ///< User requested toggling Dark/Light UI theme.
  std::optional<float> volume;              ///< Requested volume level in [0.0, 1.0].
  std::optional<size_t> selected_channel;   ///< Index of newly selected channel.
  std::optional<std::string> playlist_url;  ///< Newly submitted playlist/stream URL.
  std::optional<int> selected_quality;      ///< Requested HLS quality index (-1 = Auto).
  std::optional<int> selected_audio_track;  ///< Requested audio rendition index (>= 0).

  /** @brief Returns true if no user action was triggered during this frame. */
  [[nodiscard]] bool empty() const noexcept {
    return !play && !pause && !stop && !toggle_side_panel && !reconnect && !toggle_theme &&
           !volume.has_value() && !selected_channel.has_value() && !playlist_url.has_value() &&
           !selected_quality.has_value() && !selected_audio_track.has_value();
  }
};

}  // namespace iptv::gui
