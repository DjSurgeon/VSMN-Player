#include "iptv/gui/m3u_channel_parser.hpp"

#include <cstddef>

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
    std::string_view line;
    if (nl == std::string_view::npos) {
      line = text.substr(pos);
      pos = text.size();
    } else {
      line = text.substr(pos, nl - pos);
      pos = nl + 1;
    }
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
      ChannelEntry entry;
      entry.name = std::move(name);
      entry.url = std::string(t);
      entry.group = std::move(group);
      result.push_back(std::move(entry));
      pending = false;
    }
  }
  return result;
}

}  // namespace gui
}  // namespace iptv
