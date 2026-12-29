#pragma once

#include <filesystem>
#include <string>
#include <unordered_set>

namespace iptv::gui {

/**
 * @brief Resolves the default favorites JSON path under XDG_CONFIG_HOME or ~/.config.
 * @return Path to `<config_dir>/vsmn-player/favorites.json`.
 */
[[nodiscard]] std::filesystem::path defaultFavoritesPath();

/**
 * @brief Loads persisted favorite channel URLs from a JSON array file.
 * @param path Path to the favorites JSON file.
 * @return Set of favorite URLs, or empty set if the file is missing, empty, or corrupted.
 */
[[nodiscard]] std::unordered_set<std::string> loadFavorites(const std::filesystem::path& path);

/**
 * @brief Atomically saves favorite channel URLs to a JSON array file (.tmp + rename).
 * @param path Target JSON file path (parent directories are created if needed).
 * @param urls Set of favorite channel URLs to persist.
 * @return True if the file was written and renamed successfully, false otherwise.
 */
bool saveFavorites(const std::filesystem::path& path, const std::unordered_set<std::string>& urls);

}  // namespace iptv::gui
