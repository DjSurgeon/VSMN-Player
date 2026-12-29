#pragma once

#include <string>
#include <unordered_set>
#include <vector>

namespace iptv::gui {

/** @brief Active view tab in the channel list side panel. */
enum class ChannelTab { All, Groups, Favorites };

/** @brief Single selectable IPTV channel entry parsed from an M3U/M3U8 playlist. */
struct ChannelEntry {
  std::string name;   ///< Display name of the channel.
  std::string url;    ///< Stream URL (may include |User-Agent=|Referer= pipe headers).
  std::string group;  ///< Optional category or group title.
};

/** @brief Channel list state rendered by the GUI side panel. */
struct ChannelListState {
  std::vector<ChannelEntry> channels;             ///< Available channels in display order.
  bool loading{false};                            ///< True while a playlist fetch/parse runs.
  std::string filter;                             ///< Active search filter text.
  ChannelTab active_tab{ChannelTab::All};         ///< Currently selected channel list tab.
  std::string selected_group;                     ///< Active group filter when in Groups tab.
  std::unordered_set<std::string> favorite_urls;  ///< O(1) lookup set of favorited stream URLs.
};

}  // namespace iptv::gui
