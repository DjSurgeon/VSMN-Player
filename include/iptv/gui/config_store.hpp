#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace iptv::gui {

/** @brief Persistent user session and UI configuration stored in config.json. */
struct AppConfig {
  int schema_version{1};                      ///< Schema version for forward-compatible extensions.
  std::string last_playlist_url;              ///< Most recently opened playlist or stream URL.
  std::vector<std::string> recent_playlists;  ///< MRU list of recent playlists (max 10).
  float volume{1.0f};                         ///< Saved master audio volume in [0.0, 1.0].
  float side_panel_width{300.0f};
  std::string theme{"dark"};  ///< Saved UI theme ("dark" or "light").             ///< Saved side
                              ///< panel width in pixels [180, 600].
};

/**
 * @brief Resolves default config.json path under XDG_CONFIG_HOME or ~/.config.
 * @return Path to `<config_dir>/vsmn-player/config.json`.
 */
[[nodiscard]] std::filesystem::path defaultConfigPath();

/**
 * @brief Updates last_playlist_url and prepends url to recent_playlists (MRU, deduplicated).
 * @param config Mutable AppConfig to update.
 * @param url Playlist or stream URL/path to record (ignored if empty).
 * @param max_entries Maximum number of recent entries to keep (default 10).
 */
void recordRecentPlaylist(AppConfig& config, std::string_view url, std::size_t max_entries = 10);

/**
 * @brief Loads AppConfig from JSON, ignoring unknown keys and recovering safely on errors.
 * @param path Path to config.json.
 * @return Loaded AppConfig with clamped numeric fields, or defaults if missing/corrupted.
 */
[[nodiscard]] AppConfig loadAppConfig(const std::filesystem::path& path);

/**
 * @brief Atomically writes AppConfig to JSON (.tmp + rename), creating parent directories.
 * @param path Target config.json path.
 * @param config Configuration to persist.
 * @return True on success, false on I/O failure.
 */
bool saveAppConfig(const std::filesystem::path& path, const AppConfig& config);

}  // namespace iptv::gui
