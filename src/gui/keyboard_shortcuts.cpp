#include "iptv/gui/keyboard_shortcuts.hpp"

#include "iptv/gui/playback_controls_bar.hpp"

namespace iptv::gui {

namespace {
constexpr float kVolumeStep = 0.05f;
}  // namespace

bool applyKeyboardShortcut(ShortcutKey key, const PlayerState& state, std::size_t channel_count,
                           float& last_unmuted_volume, UiCommands& out_commands) noexcept {
  switch (key) {
    case ShortcutKey::Space: {
      const auto caps = computeControlCapabilities(state.status);
      if (caps.show_pause_button) {
        out_commands.pause = true;
        return true;
      }
      if (caps.can_play) {
        out_commands.play = true;
        return true;
      }
      return false;
    }
    case ShortcutKey::Mute: {
      out_commands.volume = computeMuteToggleVolume(clampVolume(state.volume), last_unmuted_volume);
      return true;
    }
    case ShortcutKey::VolumeUp:
    case ShortcutKey::VolumeDown: {
      const float delta = (key == ShortcutKey::VolumeUp) ? kVolumeStep : -kVolumeStep;
      const float next = clampVolume(clampVolume(state.volume) + delta);
      if (next > 0.0f) {
        last_unmuted_volume = next;
      }
      out_commands.volume = next;
      return true;
    }
    case ShortcutKey::ChannelNext:
    case ShortcutKey::ChannelPrev: {
      if (channel_count <= 1) {
        return false;
      }
      const std::size_t cur = state.current_channel_index.value_or(0) % channel_count;
      out_commands.selected_channel = (key == ShortcutKey::ChannelNext)
                                          ? ((cur + 1) % channel_count)
                                          : ((cur + channel_count - 1) % channel_count);
      return true;
    }
  }
  return false;
}

}  // namespace iptv::gui
