#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "iptv/gui/playlist_url_input.hpp"

namespace iptv {
namespace gui {

TEST(PlaylistUrlInputTest, AcceptsValidHttpAndHttpsUrlsWithTrimming) {
  auto res = iptv::gui::validatePlaylistUrlInput("  https://example.com/list.m3u8 \t ");
  EXPECT_TRUE(res.valid);
  EXPECT_EQ(res.normalized_url, "https://example.com/list.m3u8");
  EXPECT_TRUE(res.error_message.empty());

  auto res2 = iptv::gui::validatePlaylistUrlInput("http://127.0.0.1:8080/live.m3u8");
  EXPECT_TRUE(res2.valid);
  EXPECT_EQ(res2.normalized_url, "http://127.0.0.1:8080/live.m3u8");
}

TEST(PlaylistUrlInputTest, PreservesPipeHeadersUserAgentAndReferer) {
  const std::string raw =
      "https://example.com/live.m3u8|User-Agent=VLC/3.0|Referer=https://example.com/";
  auto res = iptv::gui::validatePlaylistUrlInput(raw);
  EXPECT_TRUE(res.valid);
  EXPECT_EQ(res.normalized_url, raw);
  EXPECT_TRUE(res.error_message.empty());
}

TEST(PlaylistUrlInputTest, RejectsEmptyUnsupportedSchemesAndEmptyHost) {
  const char* const inputs[] = {"",
                                "   \t ",
                                "ftp://example.com/a.m3u8",
                                "file:///etc/passwd",
                                "https://",
                                "http://|User-Agent=foo"};
  for (const char* input : inputs) {
    auto res = iptv::gui::validatePlaylistUrlInput(input);
    EXPECT_FALSE(res.valid);
    EXPECT_FALSE(res.error_message.empty());
  }
}

TEST(PlaylistUrlInputTest, RejectsCrlfHeaderInjection) {
  auto res1 = iptv::gui::validatePlaylistUrlInput("https://example.com/a.m3u8\r\nX-Injected: 1");
  EXPECT_FALSE(res1.valid);
  EXPECT_FALSE(res1.error_message.empty());

  auto res2 = iptv::gui::validatePlaylistUrlInput("https://example.com/a.m3u8\nfoo");
  EXPECT_FALSE(res2.valid);
  EXPECT_FALSE(res2.error_message.empty());
}

}  // namespace gui
}  // namespace iptv

TEST(PlaylistUrlInputTest, AcceptsExistingLocalM3uAndM3u8Files) {
  const auto dir = std::filesystem::temp_directory_path() / "vsmn_local_m3u_test";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  std::filesystem::create_directories(dir, ec);

  const auto f1 = dir / "channels.m3u";
  const auto f2 = dir / "LIVE.M3U8";
  {
    std::ofstream(f1, std::ios::binary) << "#EXTM3U\n";
  }
  {
    std::ofstream(f2, std::ios::binary) << "#EXTM3U\n";
  }

  const auto r1 = iptv::gui::validatePlaylistUrlInput("  " + f1.string() + "  ");
  EXPECT_TRUE(r1.valid);
  EXPECT_EQ(r1.normalized_url, f1.string());

  const auto r2 = iptv::gui::validatePlaylistUrlInput(f2.string());
  EXPECT_TRUE(r2.valid);
  EXPECT_EQ(r2.normalized_url, f2.string());

  std::filesystem::remove_all(dir, ec);
}

TEST(PlaylistUrlInputTest, RejectsMissingLocalFileDirectoryAndNonM3uExtension) {
  const auto dir = std::filesystem::temp_directory_path() / "vsmn_local_m3u_reject";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  std::filesystem::create_directories(dir, ec);

  const auto txt = dir / "notes.txt";
  {
    std::ofstream(txt, std::ios::binary) << "hello";
  }

  EXPECT_FALSE(iptv::gui::validatePlaylistUrlInput((dir / "missing.m3u").string()).valid);
  EXPECT_FALSE(iptv::gui::validatePlaylistUrlInput(dir.string()).valid);
  EXPECT_FALSE(iptv::gui::validatePlaylistUrlInput(txt.string()).valid);

  std::filesystem::remove_all(dir, ec);
}