#pragma once

#include <cstddef>

#include "iptv/gui/player_state.hpp"
#include "iptv/gui/ui_commands.hpp"

namespace iptv::gui {

/** @brief Global playback keyboard shortcuts supported outside text inputs. */
enum class ShortcutKey { Space, Mute, VolumeUp, VolumeDown, ChannelNext, ChannelPrev };

/**
 * @brief Translates a global keyboard shortcut into a UiCommands intent.
 * @param key Logical shortcut key pressed.
 * @param state Current player UI state snapshot.
 * @param channel_count Total number of channels in the active channel list.
 * @param last_unmuted_volume In/out remembered non-zero volume for mute toggle.
 * @param out_commands Output command accumulator populated when an action applies.
 * @return True if a command was emitted, false on no-op.
 */
bool applyKeyboardShortcut(ShortcutKey key, const PlayerState& state, std::size_t channel_count,
                           float& last_unmuted_volume, UiCommands& out_commands) noexcept;

}  // namespace iptv::gui
