#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "iptv/gui/channel_list_state.hpp"
#include "iptv/gui/gui_layout.hpp"
#include "iptv/gui/ui_commands.hpp"

namespace iptv::gui {

/** @brief Aggregated channel group entry for the Groups tab. */
struct GroupSummary {
  std::string name;      ///< Group display name ("Uncategorized" when empty).
  std::size_t count{0};  ///< Number of channels belonging to this group.
};

/**
 * @brief Returns original channel indices matching state.filter (case-insensitive on name/group).
 * @param state Channel list state containing channels and active filter string.
 * @return Vector of matching indices into state.channels, preserving original order.
 */
[[nodiscard]] std::vector<size_t> filterChannelIndices(const ChannelListState& state);

/**
 * @brief Extracts unique channel groups sorted alphabetically with channel counts.
 * @param state Channel list state containing channels.
 * @return Sorted vector of GroupSummary entries.
 */
[[nodiscard]] std::vector<GroupSummary> extractUniqueGroups(const ChannelListState& state);

/**
 * @brief Filters channel indices by active tab (All/Groups/Favorites) and case-insensitive query.
 * @param state Channel list state (tab, selected_group, favorite_urls, channels).
 * @param query Case-insensitive search substring matched against name and group.
 * @return Matching indices into state.channels preserving original order.
 */
[[nodiscard]] std::vector<size_t> filterChannelIndicesForTab(const ChannelListState& state,
                                                             std::string_view query);

/**
 * @brief Toggles a channel URL in state.favorite_urls.
 * @param state Mutable channel list state.
 * @param url Channel stream URL to toggle.
 * @return True if url is now a favorite, false if it was removed.
 */
bool toggleFavoriteUrl(ChannelListState& state, const std::string& url);

/**
 * @brief Renders the collapsible M3U8 channel list side panel with All/Groups/Favorites tabs.
 * @param bounds Screen-space rectangle computed by computeMainLayout().
 * @param state Mutable channel list state (tabs, selected group, favorites).
 * @param active_channel Currently playing channel index, if any.
 * @param filter_text Mutable UI search buffer bound to the search input box.
 * @param out_commands Command struct populated when the user selects a channel.
 */
void drawChannelListPanel(const LayoutRect& bounds, ChannelListState& state,
                          std::optional<size_t> active_channel, std::string& filter_text,
                          UiCommands& out_commands);

/**
 * @brief Computes a centered scroll-Y target when active_row is outside the visible viewport.
 * @param active_row Zero-based row index in the currently filtered list.
 * @param row_height Height of a single list row in pixels.
 * @param viewport_height Visible scroll region height in pixels.
 * @param current_scroll_y Current vertical scroll offset in pixels.
 * @return New scroll-Y offset if scrolling is needed, or std::nullopt if already visible/invalid.
 */
[[nodiscard]] std::optional<float> computeAutoScrollY(std::size_t active_row, float row_height,
                                                      float viewport_height,
                                                      float current_scroll_y) noexcept;
}  // namespace iptv::gui
