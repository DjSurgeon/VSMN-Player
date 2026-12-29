#pragma once

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "iptv/gui/channel_list_state.hpp"

namespace iptv {
namespace gui {

/**
 * @brief Parses an M3U channel list into channel entries.
 * @param m3u_text Raw M3U playlist text, optionally preceded by a UTF-8 BOM.
 * @return Parsed channel entries, or empty vector for HLS video playlists.
 */
[[nodiscard]] std::vector<ChannelEntry> parseM3uChannelList(std::string_view m3u_text);

/** @brief Optional HTTP text fetcher callback for remote M3U playlist URLs. */
using TextFetcher = std::function<std::optional<std::string>(std::string_view)>;

/**
 * @brief Loads and parses an IPTV M3U channel list from a local file path or HTTP(S) URL.
 * @param source Local file path or http(s):// URL (pipe headers stripped when fetching).
 * @return Parsed ChannelEntry list, or empty vector on error / HLS video playlist.
 */
[[nodiscard]] std::vector<ChannelEntry> loadChannelListFromSource(
    std::string_view source, const TextFetcher& http_fetcher = {});

}  // namespace gui
}  // namespace iptv
