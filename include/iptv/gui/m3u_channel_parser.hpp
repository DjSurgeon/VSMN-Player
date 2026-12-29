#pragma once

#include <string_view>
#include <vector>

#include "iptv/gui/channel_list_state.hpp"

namespace iptv {
namespace gui {

/**
 * @brief Parses an M3u channel list into channel entries.
 *
 * The parser walks the input in a single pass. A line starting with
 * #EXT-X-TARGETDURATION or #EXT-X-STREAM-INF aborts parsing immediately.
 * An #EXTINF line introduces a channel whose URL is the next non-empty
 * line that does not start with '#'.
 *
 * @param m3u_text The M3u playlist text, optionally preceded by a UTF-8 BOM.
 * @return The parsed channel entries, or an empty vector when the playlist
 *         contains unsupported tags.
 */
[[nodiscard]] std::vector<ChannelEntry> parseM3uChannelList(std::string_view m3u_text);

}  // namespace gui
}  // namespace iptv
