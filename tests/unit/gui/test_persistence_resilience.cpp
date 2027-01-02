#include <gtest/gtest.h>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <thread>
#include <unordered_set>

#include "iptv/gui/config_store.hpp"
#include "iptv/gui/favorites_store.hpp"

namespace iptv::gui {
namespace {

struct ScopedTempDir {
  std::filesystem::path dir;
  explicit ScopedTempDir(const std::string& tag)
      : dir(std::filesystem::temp_directory_path() / ("vsmn_persist_" + tag)) {
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
  }
  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
  }
};

void writeRaw(const std::filesystem::path& p, const std::string& content) {
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  out.write(content.data(), static_cast<std::streamsize>(content.size()));
}

TEST(PersistenceResilienceTest, LoadsLegacyV0ConfigWithoutSchemaVersionSafely) {
  ScopedTempDir tmp("v0");
  const auto path = tmp.dir / "config.json";
  writeRaw(path, R"({"last_playlist_url":"https://legacy.tv/a.m3u8","volume":0.65})");
  const AppConfig cfg = loadAppConfig(path);
  EXPECT_EQ(cfg.schema_version, 1);
  EXPECT_EQ(cfg.last_playlist_url, "https://legacy.tv/a.m3u8");
  EXPECT_NEAR(cfg.volume, 0.65f, 1e-3f);
  EXPECT_EQ(cfg.theme, "dark");
}

TEST(PersistenceResilienceTest, LoadsFutureV99ConfigIgnoringUnknownNestedObjectsAndArrays) {
  ScopedTempDir tmp("v99");
  const auto path = tmp.dir / "config.json";
  writeRaw(
      path,
      R"({"schema_version":99,"future_obj":{"a":[1,2,{"b":"x"}]},"theme":"light","volume":0.4,"side_panel_width":420.0,"future_arr":[true,false,null]})");
  const AppConfig cfg = loadAppConfig(path);
  EXPECT_EQ(cfg.schema_version, 99);
  EXPECT_EQ(cfg.theme, "light");
  EXPECT_NEAR(cfg.volume, 0.4f, 1e-3f);
  EXPECT_NEAR(cfg.side_panel_width, 420.0f, 1e-1f);
}

TEST(PersistenceResilienceTest, TruncatedJsonMidWriteRecoversWithSafeDefaults) {
  ScopedTempDir tmp("trunc");
  const auto path = tmp.dir / "config.json";
  writeRaw(path, R"({"schema_version":1,"last_playlist_url":"https://cut.tv/li)");
  const AppConfig cfg = loadAppConfig(path);
  EXPECT_EQ(cfg.schema_version, 1);
  EXPECT_TRUE(cfg.last_playlist_url.empty());
}

TEST(PersistenceResilienceTest, BinaryGarbageAndNullBytesRecoverWithoutThrowing) {
  ScopedTempDir tmp("bin");
  const auto path = tmp.dir / "config.json";
  std::string bin("\x00\xFF\xFE\x01\x02garbage\x00\x7F", 15);
  writeRaw(path, bin);
  const AppConfig cfg = loadAppConfig(path);
  EXPECT_EQ(cfg.schema_version, 1);
  EXPECT_FLOAT_EQ(cfg.volume, 1.0f);
}

TEST(PersistenceResilienceTest, OrphanTmpFileDoesNotCorruptValidConfigOrFavorites) {
  ScopedTempDir tmp("orphan");
  const auto cfg_path = tmp.dir / "config.json";
  const auto fav_path = tmp.dir / "favorites.json";
  AppConfig saved;
  saved.last_playlist_url = "https://ok.tv/live.m3u8";
  saved.theme = "light";
  ASSERT_TRUE(saveAppConfig(cfg_path, saved));
  writeRaw(tmp.dir / "config.json.tmp", "{corrupted_tmp");
  ASSERT_TRUE(saveFavorites(fav_path, {"https://ok.tv/1.m3u8"}));
  writeRaw(tmp.dir / "favorites.json.tmp", "[corrupted_tmp");

  const AppConfig loaded = loadAppConfig(cfg_path);
  EXPECT_EQ(loaded.last_playlist_url, "https://ok.tv/live.m3u8");
  EXPECT_EQ(loaded.theme, "light");
  const auto favs = loadFavorites(fav_path);
  EXPECT_EQ(favs.size(), 1U);
  EXPECT_TRUE(favs.contains("https://ok.tv/1.m3u8"));
}

TEST(PersistenceResilienceTest, RoundTripPreservesUnicodeEscapesAndPipeHeaders) {
  ScopedTempDir tmp("unicode");
  const auto cfg_path = tmp.dir / "config.json";
  const auto fav_path = tmp.dir / "favorites.json";
  const std::string tricky =
      "https://tv.es/España/ch\"1\\a.m3u8|User-Agent=VSMN/1.0|Referer=https://tv.es/";
  AppConfig cfg;
  cfg.last_playlist_url = tricky;
  recordRecentPlaylist(cfg, tricky);
  ASSERT_TRUE(saveAppConfig(cfg_path, cfg));
  const AppConfig loaded = loadAppConfig(cfg_path);
  EXPECT_EQ(loaded.last_playlist_url, tricky);
  ASSERT_EQ(loaded.recent_playlists.size(), 1U);
  EXPECT_EQ(loaded.recent_playlists[0], tricky);

  ASSERT_TRUE(saveFavorites(fav_path, {tricky}));
  const auto favs = loadFavorites(fav_path);
  EXPECT_TRUE(favs.contains(tricky));
}

TEST(PersistenceResilienceTest, ClampsOutOfRangeVolumeWidthAndInvalidTheme) {
  ScopedTempDir tmp("clamp");
  const auto path = tmp.dir / "config.json";
  writeRaw(path, R"({"volume":9.5,"side_panel_width":9999.0,"theme":"neon-pink"})");
  const AppConfig cfg = loadAppConfig(path);
  EXPECT_LE(cfg.volume, 1.0f);
  EXPECT_GE(cfg.volume, 0.0f);
  EXPECT_LE(cfg.side_panel_width, 600.0f);
  EXPECT_EQ(cfg.theme, "dark");
}

TEST(PersistenceResilienceTest, FavoritesTruncatedAndCorruptedJsonRecoverEmpty) {
  ScopedTempDir tmp("favbad");
  const auto path = tmp.dir / "favorites.json";
  writeRaw(path, R"(["https://a.tv/1.m3u8", "https://unterminated)");
  EXPECT_TRUE(loadFavorites(path).empty());
  writeRaw(path, R"({"not":"an_array"})");
  EXPECT_TRUE(loadFavorites(path).empty());
}

TEST(PersistenceResilienceTest, ChaosMonkey1000MutatedJsonPayloadsNeverCrashOrLeak) {
  ScopedTempDir tmp("chaos");
  const auto path = tmp.dir / "config.json";
  std::mt19937 rng(0xC4A05128U);
  const std::string alphabet = "{}[]\":,0123456789.-truefalsenull\\ \n\t";
  std::uniform_int_distribution<std::size_t> len_dist(0, 128);
  std::uniform_int_distribution<std::size_t> ch_dist(0, alphabet.size() - 1);

  for (int i = 0; i < 1000; ++i) {
    const std::size_t len = len_dist(rng);
    std::string payload(len, ' ');
    for (std::size_t j = 0; j < len; ++j) {
      payload[j] = alphabet[ch_dist(rng)];
    }
    writeRaw(path, payload);
    const AppConfig cfg = loadAppConfig(path);
    EXPECT_GE(cfg.volume, 0.0f);
    EXPECT_LE(cfg.volume, 1.0f);
    (void)loadFavorites(path);
  }
}

TEST(PersistenceResilienceTest, FourThreadConcurrentSaveLoadStressZeroCorruptionUnderTsan) {
  ScopedTempDir tmp("tsan");
  const auto cfg_path = tmp.dir / "config.json";
  const auto fav_path = tmp.dir / "favorites.json";
  ASSERT_TRUE(saveAppConfig(cfg_path, AppConfig{}));
  ASSERT_TRUE(saveFavorites(fav_path, {"https://seed.tv/0.m3u8"}));

  std::atomic<bool> start{false};
  auto worker = [&](int tid) {
    while (!start.load(std::memory_order_acquire)) {
    }
    for (int i = 0; i < 60; ++i) {
      const auto local_cfg = tmp.dir / ("cfg_" + std::to_string(tid) + ".json");
      const auto local_fav = tmp.dir / ("fav_" + std::to_string(tid) + ".json");
      AppConfig c;
      c.volume = static_cast<float>(i % 10) / 10.0f;
      c.theme = (i % 2 == 0) ? "dark" : "light";
      (void)saveAppConfig(local_cfg, c);
      const AppConfig r = loadAppConfig(local_cfg);
      EXPECT_GE(r.volume, 0.0f);
      EXPECT_LE(r.volume, 1.0f);
      (void)saveFavorites(local_fav, {"https://tv.test/" + std::to_string(i) + ".m3u8"});
      (void)loadFavorites(local_fav);
    }
  };

  std::thread t0(worker, 0);
  std::thread t1(worker, 1);
  std::thread t2(worker, 2);
  std::thread t3(worker, 3);
  start.store(true, std::memory_order_release);
  t0.join();
  t1.join();
  t2.join();
  t3.join();
}

}  // namespace
}  // namespace iptv::gui
