#include "iptv/gui/m3u_channel_parser.hpp"

#include <cstddef>
#include <filesystem>
#include <fstream>

namespace iptv {
namespace gui {
namespace {

std::string_view trim(std::string_view s) {
  static constexpr std::string_view ws = " \t\r";
  std::size_t b = s.find_first_not_of(ws);
  if (b == std::string_view::npos) {
    return {};
  }
  std::size_t e = s.find_last_not_of(ws);
  return s.substr(b, e - b + 1);
}

std::string extractGroupTitle(std::string_view line) {
  constexpr std::string_view key = "group-title=\"";
  std::size_t pos = line.find(key);
  if (pos == std::string_view::npos) {
    return {};
  }
  std::size_t start = pos + key.size();
  std::size_t end = line.find('"', start);
  if (end == std::string_view::npos) {
    return {};
  }
  return std::string(line.substr(start, end - start));
}

}  // namespace

std::vector<ChannelEntry> parseM3uChannelList(std::string_view m3u_text) {
  std::vector<ChannelEntry> result;
  std::string_view text = m3u_text;
  if (text.starts_with("\xEF\xBB\xBF")) {
    text.remove_prefix(3);
  }
  bool pending = false;
  std::string name;
  std::string group;
  std::size_t pos = 0;
  while (pos < text.size()) {
    std::size_t nl = text.find('\n', pos);
    std::string_view line =
        (nl == std::string_view::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
    pos = (nl == std::string_view::npos) ? text.size() : nl + 1;
    std::string_view t = trim(line);
    if (t.empty()) {
      continue;
    }
    if (t.starts_with("#EXT-X-TARGETDURATION") || t.starts_with("#EXT-X-STREAM-INF")) {
      return {};
    }
    if (t.starts_with("#EXTINF")) {
      group = extractGroupTitle(t);
      name.clear();
      std::size_t comma = t.rfind(',');
      if (comma != std::string_view::npos) {
        std::string_view rest = trim(t.substr(comma + 1));
        if (!rest.empty()) {
          name = std::string(rest);
        }
      }
      pending = true;
      continue;
    }
    if (t.starts_with('#')) {
      continue;
    }
    if (pending) {
      if (name.empty()) {
        name = std::string(t);
      }
      result.push_back(ChannelEntry{std::move(name), std::string(t), std::move(group)});
      pending = false;
    }
  }
  return result;
}

std::vector<ChannelEntry> loadChannelListFromSource(std::string_view source,
                                                    const TextFetcher& http_fetcher) {
  const std::string_view src = trim(source);
  if (src.empty()) {
    return {};
  }
  if (src.starts_with("http://") || src.starts_with("https://")) {
    if (!http_fetcher) {
      return {};
    }
    const std::size_t pipe = src.find('|');
    const std::string_view fetch_url = (pipe == std::string_view::npos) ? src : src.substr(0, pipe);
    const auto text = http_fetcher(fetch_url);
    return text.has_value() ? parseM3uChannelList(*text) : std::vector<ChannelEntry>{};
  }
  std::error_code ec;
  const std::filesystem::path p(src);
  if (!std::filesystem::is_regular_file(p, ec)) {
    return {};
  }
  const auto sz = std::filesystem::file_size(p, ec);
  if (ec || sz == 0 || sz > 32u * 1024u * 1024u) {
    return {};
  }
  std::ifstream in(p, std::ios::binary);
  if (!in) {
    return {};
  }
  std::string content(static_cast<std::size_t>(sz), '\0');
  in.read(content.data(), static_cast<std::streamsize>(sz));
  return parseM3uChannelList(content);
}

}  // namespace gui
}  // namespace iptv
