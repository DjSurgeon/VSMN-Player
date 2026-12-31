#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_set>

#include "iptv/gui/favorites_store.hpp"

namespace iptv::gui {

TEST(FavoritesStoreTest, RoundTripSaveAndLoadPreservesPipeHeadersAndQuotes) {
  const auto dir = std::filesystem::temp_directory_path() / "vsmn_fav_test_rt";
  const auto file = dir / "favorites.json";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);

  const std::unordered_set<std::string> input = {
      "https://example.com/la1.m3u8|User-Agent=VSMN/1.0|Referer=https://rtve.es",
      "https://example.com/ch?q=\"quoted\"&p=a\\b",
  };
  ASSERT_TRUE(saveFavorites(file, input));
  const auto loaded = loadFavorites(file);
  EXPECT_EQ(loaded, input);

  std::filesystem::remove_all(dir, ec);
}

TEST(FavoritesStoreTest, MissingEmptyAndCorruptedFilesReturnEmptySafely) {
  const auto dir = std::filesystem::temp_directory_path() / "vsmn_fav_test_corrupt";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  std::filesystem::create_directories(dir, ec);

  EXPECT_TRUE(loadFavorites(dir / "does_not_exist.json").empty());

  const auto empty_file = dir / "empty.json";
  {
    std::ofstream out(empty_file, std::ios::binary);
  }
  EXPECT_TRUE(loadFavorites(empty_file).empty());

  const auto corrupt_file = dir / "corrupt.json";
  {
    std::ofstream out(corrupt_file, std::ios::binary);
    out << "[\"unterminated_string";
  }
  EXPECT_TRUE(loadFavorites(corrupt_file).empty());

  const auto garbage_file = dir / "garbage.json";
  {
    std::ofstream out(garbage_file, std::ios::binary);
    out << "not json at all {{{";
  }
  EXPECT_TRUE(loadFavorites(garbage_file).empty());

  std::filesystem::remove_all(dir, ec);
}

TEST(FavoritesStoreTest, SaveCreatesParentDirectoriesAtomicallyWithoutLeavingTmpFile) {
  const auto dir = std::filesystem::temp_directory_path() / "vsmn_fav_test_nested" / "a" / "b";
  const auto file = dir / "favorites.json";
  const auto tmp = std::filesystem::path(file.string() + ".tmp");
  std::error_code ec;
  std::filesystem::remove_all(std::filesystem::temp_directory_path() / "vsmn_fav_test_nested", ec);

  ASSERT_TRUE(saveFavorites(file, {"https://example.com/tv3.m3u8"}));
  EXPECT_TRUE(std::filesystem::is_regular_file(file, ec));
  EXPECT_FALSE(std::filesystem::exists(tmp, ec));
  EXPECT_EQ(loadFavorites(file).size(), 1u);

  std::filesystem::remove_all(std::filesystem::temp_directory_path() / "vsmn_fav_test_nested", ec);
}

}  // namespace iptv::gui
