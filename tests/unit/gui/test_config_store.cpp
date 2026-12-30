#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "iptv/gui/config_store.hpp"

namespace iptv::gui {

TEST(ConfigStoreTest, RoundTripSaveAndLoadPreservesFieldsAndPipeHeaders) {
  const auto dir = std::filesystem::temp_directory_path() / "vsmn_cfg_test_rt";
  const auto file = dir / "config.json";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);

  AppConfig input;
  input.volume = 0.65f;
  input.side_panel_width = 340.0f;
  recordRecentPlaylist(input, "https://example.com/a.m3u8|User-Agent=VSMN/1.0");
  recordRecentPlaylist(input, "https://example.com/b.m3u8");

  ASSERT_TRUE(saveAppConfig(file, input));
  const auto loaded = loadAppConfig(file);
  EXPECT_EQ(loaded.schema_version, 1);
  EXPECT_EQ(loaded.last_playlist_url, "https://example.com/b.m3u8");
  EXPECT_NEAR(loaded.volume, 0.65f, 1e-3f);
  EXPECT_NEAR(loaded.side_panel_width, 340.0f, 0.2f);
  ASSERT_EQ(loaded.recent_playlists.size(), 2u);
  EXPECT_EQ(loaded.recent_playlists[0], "https://example.com/b.m3u8");
  EXPECT_EQ(loaded.recent_playlists[1], "https://example.com/a.m3u8|User-Agent=VSMN/1.0");

  std::filesystem::remove_all(dir, ec);
}

TEST(ConfigStoreTest, RecordRecentPlaylistDeduplicatesAndCapsAt10Mru) {
  AppConfig cfg;
  for (int i = 0; i < 12; ++i) {
    recordRecentPlaylist(cfg, "https://ex.com/" + std::to_string(i) + ".m3u");
  }
  EXPECT_EQ(cfg.recent_playlists.size(), 10u);
  EXPECT_EQ(cfg.recent_playlists.front(), "https://ex.com/11.m3u");

  recordRecentPlaylist(cfg, "https://ex.com/5.m3u");
  EXPECT_EQ(cfg.recent_playlists.size(), 10u);
  EXPECT_EQ(cfg.recent_playlists.front(), "https://ex.com/5.m3u");
  EXPECT_EQ(cfg.last_playlist_url, "https://ex.com/5.m3u");
}

TEST(ConfigStoreTest, MissingCorruptedAndUnknownKeysRecoverWithSafeDefaultsAndClamping) {
  const auto dir = std::filesystem::temp_directory_path() / "vsmn_cfg_test_edge";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  std::filesystem::create_directories(dir, ec);

  const auto missing = loadAppConfig(dir / "none.json");
  EXPECT_TRUE(missing.last_playlist_url.empty());
  EXPECT_FLOAT_EQ(missing.volume, 1.0f);
  EXPECT_FLOAT_EQ(missing.side_panel_width, 300.0f);

  const auto corrupt = dir / "corrupt.json";
  {
    std::ofstream out(corrupt, std::ios::binary);
    out << "{\"last_playlist_url\": \"unterminated";
  }
  EXPECT_TRUE(loadAppConfig(corrupt).last_playlist_url.empty());

  const auto future = dir / "future.json";
  {
    std::ofstream out(future, std::ios::binary);
    out << "{\"schema_version\": 2, \"future_flag\": true, \"nested\": {\"a\": [1, 2]}, "
           "\"volume\": 2.5, \"side_panel_width\": 50.0, \"last_playlist_url\": \"https://ok\"}";
  }
  const auto parsed = loadAppConfig(future);
  EXPECT_EQ(parsed.schema_version, 2);
  EXPECT_EQ(parsed.last_playlist_url, "https://ok");
  EXPECT_FLOAT_EQ(parsed.volume, 1.0f);
  EXPECT_FLOAT_EQ(parsed.side_panel_width, 180.0f);

  std::filesystem::remove_all(dir, ec);
}

TEST(ConfigStoreTest, SaveCreatesParentDirectoriesAtomicallyWithoutTmp) {
  const auto base = std::filesystem::temp_directory_path() / "vsmn_cfg_test_nested";
  const auto file = base / "x" / "y" / "config.json";
  const auto tmp = std::filesystem::path(file.string() + ".tmp");
  std::error_code ec;
  std::filesystem::remove_all(base, ec);

  AppConfig cfg;
  recordRecentPlaylist(cfg, "https://ex.com/live.m3u8");
  ASSERT_TRUE(saveAppConfig(file, cfg));
  EXPECT_TRUE(std::filesystem::is_regular_file(file, ec));
  EXPECT_FALSE(std::filesystem::exists(tmp, ec));

  std::filesystem::remove_all(base, ec);
}

}  // namespace iptv::gui
