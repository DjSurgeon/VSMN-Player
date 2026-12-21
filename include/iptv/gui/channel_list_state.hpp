#pragma once

#include <string>
#include <vector>

namespace iptv::gui {

/** @brief Single selectable IPTV channel entry parsed from an M3U/M3U8 playlist. */
struct ChannelEntry {
  std::string name;   ///< Display name of the channel.
  std::string url;    ///< Stream URL (may include |User-Agent=|Referer= pipe headers).
  std::string group;  ///< Optional category or group title.
};

/** @brief Read-only channel list snapshot rendered by the GUI side panel. */
struct ChannelListState {
  std::vector<ChannelEntry> channels;  ///< Available channels in display order.
  bool loading{false};                 ///< True while a playlist fetch/parse is in progress.
  std::string filter;                  ///< Active search filter text.
};

}  // namespace iptv::gui
