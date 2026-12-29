#include "iptv/gui/favorites_store.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <vector>

namespace iptv::gui {

namespace {

std::string escapeJsonString(const std::string& input) {
  std::string out;
  out.reserve(input.size() + 4);
  for (char c : input) {
    if (c == '\\' || c == '"') {
      out.push_back('\\');
      out.push_back(c);
    } else if (c == '\n') {
      out += "\\n";
    } else if (c == '\r') {
      out += "\\r";
    } else if (c == '\t') {
      out += "\\t";
    } else {
      out.push_back(c);
    }
  }
  return out;
}

}  // namespace

std::filesystem::path defaultFavoritesPath() {
  if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg != nullptr && xdg[0] != '\0') {
    return std::filesystem::path(xdg) / "vsmn-player" / "favorites.json";
  }
  if (const char* home = std::getenv("HOME"); home != nullptr && home[0] != '\0') {
    return std::filesystem::path(home) / ".config" / "vsmn-player" / "favorites.json";
  }
  return std::filesystem::path("favorites.json");
}

std::unordered_set<std::string> loadFavorites(const std::filesystem::path& path) {
  std::error_code ec;
  if (!std::filesystem::is_regular_file(path, ec)) {
    return {};
  }
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    return {};
  }
  const std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  std::unordered_set<std::string> result;
  std::size_t i = 0;
  const std::size_t n = content.size();
  while (i < n && content[i] != '[') {
    ++i;
  }
  if (i >= n) {
    return {};
  }
  ++i;
  while (i < n) {
    while (i < n && content[i] != '"' && content[i] != ']') {
      ++i;
    }
    if (i >= n || content[i] == ']') {
      break;
    }
    ++i;
    std::string val;
    bool closed = false;
    while (i < n) {
      if (content[i] == '\\' && i + 1 < n) {
        const char next = content[++i];
        if (next == 'n') {
          val.push_back('\n');
        } else if (next == 'r') {
          val.push_back('\r');
        } else if (next == 't') {
          val.push_back('\t');
        } else {
          val.push_back(next);
        }
        ++i;
      } else if (content[i] == '"') {
        closed = true;
        ++i;
        break;
      } else {
        val.push_back(content[i++]);
      }
    }
    if (!closed) {
      return {};
    }
    if (!val.empty()) {
      result.insert(std::move(val));
    }
  }
  return result;
}

bool saveFavorites(const std::filesystem::path& path, const std::unordered_set<std::string>& urls) {
  std::error_code ec;
  if (path.has_parent_path()) {
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec) {
      return false;
    }
  }
  std::vector<std::string> sorted(urls.begin(), urls.end());
  std::sort(sorted.begin(), sorted.end());
  std::filesystem::path tmp = path;
  tmp += ".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) {
      return false;
    }
    out << "[\n";
    for (std::size_t idx = 0; idx < sorted.size(); ++idx) {
      out << "  \"" << escapeJsonString(sorted[idx]) << "\"";
      if (idx + 1 < sorted.size()) {
        out << ",";
      }
      out << "\n";
    }
    out << "]\n";
    out.flush();
    if (!out.good()) {
      std::filesystem::remove(tmp, ec);
      return false;
    }
  }
  std::filesystem::rename(tmp, path, ec);
  if (ec) {
    std::filesystem::remove(tmp, ec);
    return false;
  }
  return true;
}

}  // namespace iptv::gui
