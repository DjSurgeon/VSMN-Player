#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "iptv/gui/channel_list_state.hpp"
#include "iptv/gui/gui_layout.hpp"
#include "iptv/gui/ui_commands.hpp"

namespace iptv::gui {

/**
 * @brief Returns original channel indices matching state.filter (case-insensitive on name/group).
 * @param state Read-only channel list snapshot containing channels and active filter string.
 * @return Vector of matching indices into state.channels, preserving original order.
 */
[[nodiscard]] std::vector<size_t> filterChannelIndices(const ChannelListState& state);

/**
 * @brief Renders the collapsible M3U8 channel list side panel using ImGuiListClipper.
 * @param bounds Screen-space rectangle computed by computeMainLayout().
 * @param state Read-only channel list snapshot.
 * @param active_channel Currently playing channel index, if any.
 * @param filter_text Mutable UI search buffer bound to the search input box.
 * @param out_commands Command struct populated when the user selects a channel.
 */
void drawChannelListPanel(const LayoutRect& bounds, const ChannelListState& state,
                          std::optional<size_t> active_channel, std::string& filter_text,
                          UiCommands& out_commands);

}  // namespace iptv::gui
