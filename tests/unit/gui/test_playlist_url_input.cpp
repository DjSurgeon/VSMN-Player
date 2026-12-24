#include <gtest/gtest.h>

#include <string>

#include "iptv/gui/playlist_url_input.hpp"

namespace iptv {
namespace gui {

TEST(PlaylistUrlInputTest, AcceptsValidHttpAndHttpsUrlsWithTrimming) {
  auto res = validatePlaylistUrlInput("  https://example.com/list.m3u8 \t ");
  EXPECT_TRUE(res.valid);
  EXPECT_EQ(res.normalized_url, "https://example.com/list.m3u8");
  EXPECT_TRUE(res.error_message.empty());

  auto res2 = validatePlaylistUrlInput("http://127.0.0.1:8080/live.m3u8");
  EXPECT_TRUE(res2.valid);
  EXPECT_EQ(res2.normalized_url, "http://127.0.0.1:8080/live.m3u8");
}

TEST(PlaylistUrlInputTest, PreservesPipeHeadersUserAgentAndReferer) {
  const std::string raw =
      "https://example.com/live.m3u8|User-Agent=VLC/3.0|Referer=https://example.com/";
  auto res = validatePlaylistUrlInput(raw);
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
    auto res = validatePlaylistUrlInput(input);
    EXPECT_FALSE(res.valid);
    EXPECT_FALSE(res.error_message.empty());
  }
}

TEST(PlaylistUrlInputTest, RejectsCrlfHeaderInjection) {
  auto res1 = validatePlaylistUrlInput("https://example.com/a.m3u8\r\nX-Injected: 1");
  EXPECT_FALSE(res1.valid);
  EXPECT_FALSE(res1.error_message.empty());

  auto res2 = validatePlaylistUrlInput("https://example.com/a.m3u8\nfoo");
  EXPECT_FALSE(res2.valid);
  EXPECT_FALSE(res2.error_message.empty());
}

}  // namespace gui
}  // namespace iptv
