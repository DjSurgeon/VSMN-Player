#include "iptv/gui/config_store.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>

namespace iptv::gui {

namespace {

std::string escapeJson(std::string_view input) {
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

bool parseJsonString(const std::string& s, std::size_t& i, std::string& out) {
  if (i >= s.size() || s[i] != '"') {
    return false;
  }
  ++i;
  out.clear();
  while (i < s.size()) {
    if (s[i] == '\\' && i + 1 < s.size()) {
      const char next = s[++i];
      out.push_back(next == 'n' ? '\n' : (next == 'r' ? '\r' : (next == 't' ? '\t' : next)));
      ++i;
    } else if (s[i] == '"') {
      ++i;
      return true;
    } else {
      out.push_back(s[i++]);
    }
  }
  return false;
}

void skipWs(const std::string& s, std::size_t& i) {
  while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) {
    ++i;
  }
}

void skipUnknownValue(const std::string& s, std::size_t& i) {
  skipWs(s, i);
  if (i >= s.size()) {
    return;
  }
  if (s[i] == '"') {
    std::string dummy;
    parseJsonString(s, i, dummy);
  } else if (s[i] == '[' || s[i] == '{') {
    const char open = s[i];
    const char close = (open == '[') ? ']' : '}';
    int depth = 0;
    while (i < s.size()) {
      if (s[i] == '"') {
        std::string dummy;
        if (!parseJsonString(s, i, dummy)) {
          return;
        }
        continue;
      }
      if (s[i] == open) {
        ++depth;
      } else if (s[i] == close && --depth == 0) {
        ++i;
        return;
      }
      ++i;
    }
  } else {
    while (i < s.size() && s[i] != ',' && s[i] != '}' && s[i] != ']') {
      ++i;
    }
  }
}

float clampFloat(float v, float lo, float hi, float fallback) noexcept {
  return std::isfinite(v) ? std::clamp(v, lo, hi) : fallback;
}

}  // namespace

std::filesystem::path defaultConfigPath() {
  if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg != nullptr && xdg[0] != '\0') {
    return std::filesystem::path(xdg) / "vsmn-player" / "config.json";
  }
  if (const char* home = std::getenv("HOME"); home != nullptr && home[0] != '\0') {
    return std::filesystem::path(home) / ".config" / "vsmn-player" / "config.json";
  }
  return std::filesystem::path("config.json");
}

void recordRecentPlaylist(AppConfig& config, std::string_view url, std::size_t max_entries) {
  if (url.empty()) {
    return;
  }
  const std::string entry(url);
  config.last_playlist_url = entry;
  auto& rec = config.recent_playlists;
  rec.erase(std::remove(rec.begin(), rec.end(), entry), rec.end());
  rec.insert(rec.begin(), entry);
  if (max_entries > 0 && rec.size() > max_entries) {
    rec.resize(max_entries);
  }
}

AppConfig loadAppConfig(const std::filesystem::path& path) {
  AppConfig cfg;
  std::error_code ec;
  if (!std::filesystem::is_regular_file(path, ec)) {
    return cfg;
  }
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    return cfg;
  }
  const std::string s((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  std::size_t i = 0;
  skipWs(s, i);
  if (i >= s.size() || s[i] != '{') {
    return cfg;
  }
  ++i;
  while (i < s.size()) {
    skipWs(s, i);
    if (i >= s.size() || s[i] == '}') {
      break;
    }
    if (s[i] == ',') {
      ++i;
      continue;
    }
    std::string key;
    if (!parseJsonString(s, i, key)) {
      return AppConfig{};
    }
    skipWs(s, i);
    if (i >= s.size() || s[i] != ':') {
      return AppConfig{};
    }
    ++i;
    skipWs(s, i);
    if (key == "last_playlist_url") {
      if (!parseJsonString(s, i, cfg.last_playlist_url)) {
        return AppConfig{};
      }
    } else if (key == "recent_playlists" && i < s.size() && s[i] == '[') {
      ++i;
      cfg.recent_playlists.clear();
      while (i < s.size()) {
        skipWs(s, i);
        if (i < s.size() && s[i] == ']') {
          ++i;
          break;
        }
        if (i < s.size() && s[i] == ',') {
          ++i;
          continue;
        }
        std::string item;
        if (!parseJsonString(s, i, item)) {
          return AppConfig{};
        }
        if (!item.empty() && cfg.recent_playlists.size() < 10) {
          cfg.recent_playlists.push_back(std::move(item));
        }
      }
    } else if (key == "theme") {
      std::string val;
      if (!parseJsonString(s, i, val)) {
        return AppConfig{};
      }
      cfg.theme = (val == "light") ? "light" : "dark";
    } else if (key == "volume" || key == "side_panel_width" || key == "schema_version") {
      const std::size_t start = i;
      while (i < s.size() && s[i] != ',' && s[i] != '}') {
        ++i;
      }
      try {
        const std::string num = s.substr(start, i - start);
        if (key == "volume") {
          cfg.volume = clampFloat(std::stof(num), 0.0f, 1.0f, 1.0f);
        } else if (key == "side_panel_width") {
          cfg.side_panel_width = clampFloat(std::stof(num), 180.0f, 600.0f, 300.0f);
        } else {
          cfg.schema_version = std::max(1, std::stoi(num));
        }
      } catch (...) {
        return AppConfig{};
      }
    } else {
      skipUnknownValue(s, i);
    }
  }
  return cfg;
}

bool saveAppConfig(const std::filesystem::path& path, const AppConfig& config) {
  std::error_code ec;
  if (path.has_parent_path()) {
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec) {
      return false;
    }
  }
  std::filesystem::path tmp = path;
  tmp += ".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) {
      return false;
    }
    out << "{\n"
        << "  \"schema_version\": " << config.schema_version << ",\n"
        << "  \"last_playlist_url\": \"" << escapeJson(config.last_playlist_url) << "\",\n"
        << "  \"volume\": " << std::fixed << std::setprecision(3)
        << clampFloat(config.volume, 0.0f, 1.0f, 1.0f) << ",\n"
        << "  \"side_panel_width\": " << std::fixed << std::setprecision(1)
        << clampFloat(config.side_panel_width, 180.0f, 600.0f, 300.0f) << ",\n"
        << "  \"theme\": \"" << (config.theme == "light" ? "light" : "dark") << "\",\n"
        << "  \"recent_playlists\": [";
    for (std::size_t idx = 0; idx < config.recent_playlists.size(); ++idx) {
      out << (idx == 0 ? "\n    \"" : ",\n    \"") << escapeJson(config.recent_playlists[idx])
          << "\"";
    }
    out << (config.recent_playlists.empty() ? "]\n" : "\n  ]\n") << "}\n";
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
