#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

#include "iptv/gui/m3u_channel_parser.hpp"

namespace iptv::gui {

TEST(M3uChannelParserTest, ParsesStandardIptvEntriesWithGroupAndPipeHeaders) {
  const std::string m3u =
      "\xEF\xBB\xBF#EXTM3U\r\n"
      "#EXTINF:-1 group-title=\"News\",Channel One\r\n"
      "http://example.com/one.ts|User-Agent=VSMN|Referer=https://ex.com\r\n";
  const auto channels = parseM3uChannelList(m3u);
  ASSERT_EQ(channels.size(), 1u);
  EXPECT_EQ(channels[0].name, "Channel One");
  EXPECT_EQ(channels[0].group, "News");
  EXPECT_EQ(channels[0].url, "http://example.com/one.ts|User-Agent=VSMN|Referer=https://ex.com");
}

TEST(M3uChannelParserTest, HandlesMissingGroupMissingNameAndOrphanExtinf) {
  const std::string m3u =
      "#EXTM3U\n"
      "#EXTINF:-1,\n"
      "http://example.com/noname.ts\n"
      "#EXTINF:-1,Orphan\n";
  const auto channels = parseM3uChannelList(m3u);
  ASSERT_EQ(channels.size(), 1u);
  EXPECT_EQ(channels[0].name, "http://example.com/noname.ts");
  EXPECT_EQ(channels[0].group, "");
  EXPECT_EQ(channels[0].url, "http://example.com/noname.ts");
}

TEST(M3uChannelParserTest, RejectsHlsMediaAndMasterPlaylists) {
  EXPECT_TRUE(parseM3uChannelList("#EXTM3U\n#EXT-X-TARGETDURATION:6\nseg.ts\n").empty());
  EXPECT_TRUE(parseM3uChannelList("#EXTM3U\n#EXT-X-STREAM-INF:BANDWIDTH=1000\nvar.m3u8\n").empty());
}

TEST(M3uChannelParserTest, ChaosMonkeyMalformedInputsNeverCrash) {
  EXPECT_NO_THROW(static_cast<void>(parseM3uChannelList("")));
  EXPECT_NO_THROW(static_cast<void>(parseM3uChannelList(std::string("\x00\xFF#EXTINF:,\n", 13))));
  EXPECT_NO_THROW(static_cast<void>(parseM3uChannelList("#EXTINF:-1 group-title=\"abc\n")));
  EXPECT_NO_THROW(static_cast<void>(parseM3uChannelList("#EXTINF:-1,A\n#EXTINF:-1,B\n")));
}

TEST(M3uChannelParserTest, Benchmark5000ChannelsUnderBudget) {
  std::string m3u = "#EXTM3U\n";
  m3u.reserve(5000 * 64);
  for (int i = 0; i < 5000; ++i) {
    m3u += "#EXTINF:-1 group-title=\"G\",Ch" + std::to_string(i) + "\nhttp://ex.com/" +
           std::to_string(i) + ".m3u8\n";
  }
  const auto t0 = std::chrono::steady_clock::now();
  const auto channels = parseM3uChannelList(m3u);
  const auto ms =
      std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0)
          .count();
  EXPECT_EQ(channels.size(), 5000u);
  EXPECT_LT(ms, 100);
}

TEST(M3uChannelParserTest, LoadFromSourceReadsLocalM3uFile) {
  const auto tmp = std::filesystem::temp_directory_path() / "vsmn_test_ux10.m3u";
  {
    std::ofstream out(tmp, std::ios::binary);
    out << "#EXTM3U\n#EXTINF:-1 group-title=\"ES\",La 1\nhttps://ex.com/la1.m3u8\n";
  }
  const auto channels = loadChannelListFromSource(tmp.string());
  std::error_code ec;
  std::filesystem::remove(tmp, ec);
  ASSERT_EQ(channels.size(), 1u);
  EXPECT_EQ(channels[0].name, "La 1");
  EXPECT_EQ(channels[0].group, "ES");
  EXPECT_EQ(channels[0].url, "https://ex.com/la1.m3u8");
}

TEST(M3uChannelParserTest, LoadFromSourceHandlesMissingFileAndEmptySource) {
  EXPECT_TRUE(loadChannelListFromSource("").empty());
  EXPECT_TRUE(loadChannelListFromSource("   ").empty());
  EXPECT_TRUE(loadChannelListFromSource("/tmp/vsmn_nonexistent_ux10_xyz.m3u").empty());
  EXPECT_TRUE(loadChannelListFromSource("https://ex.com/list.m3u").empty());
}

TEST(M3uChannelParserTest, LoadFromSourceUsesHttpFetcherAndRejectsHls) {
  std::string captured_url;
  const TextFetcher ok_fetcher = [&](std::string_view url) -> std::optional<std::string> {
    captured_url = std::string(url);
    return "#EXTM3U\n#EXTINF:-1 group-title=\"Live\",TV3\nhttps://ex.com/tv3.m3u8\n";
  };
  const auto channels =
      loadChannelListFromSource("https://ex.com/list.m3u|User-Agent=VSMN", ok_fetcher);
  EXPECT_EQ(captured_url, "https://ex.com/list.m3u");
  ASSERT_EQ(channels.size(), 1u);
  EXPECT_EQ(channels[0].name, "TV3");

  const TextFetcher hls_fetcher = [](std::string_view) -> std::optional<std::string> {
    return "#EXTM3U\n#EXT-X-TARGETDURATION:4\nseg0.ts\n";
  };
  EXPECT_TRUE(loadChannelListFromSource("https://ex.com/stream.m3u8", hls_fetcher).empty());

  const TextFetcher fail_fetcher = [](std::string_view) -> std::optional<std::string> {
    return std::nullopt;
  };
  EXPECT_TRUE(loadChannelListFromSource("https://ex.com/404.m3u", fail_fetcher).empty());
}

}  // namespace iptv::gui
