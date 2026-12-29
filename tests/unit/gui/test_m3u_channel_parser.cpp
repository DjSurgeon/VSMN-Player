#include <gtest/gtest.h>

#include <chrono>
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
      "http://example.com/a.ts\n"
      "#EXTINF:-1,Orphan\n";
  const auto channels = parseM3uChannelList(m3u);
  ASSERT_EQ(channels.size(), 1u);
  EXPECT_EQ(channels[0].group, "");
  EXPECT_EQ(channels[0].name, channels[0].url);
}

TEST(M3uChannelParserTest, RejectsHlsMediaAndMasterPlaylists) {
  const std::string target = "#EXTM3U\n#EXT-X-TARGETDURATION:6\n";
  const std::string stream = "#EXTM3U\n#EXT-X-STREAM-INF:BANDWIDTH=1000\n";
  EXPECT_TRUE(parseM3uChannelList(target).empty());
  EXPECT_TRUE(parseM3uChannelList(stream).empty());
}

TEST(M3uChannelParserTest, ChaosMonkeyMalformedInputsNeverCrash) {
  const std::string empty;
  const std::string garbage = "\x00\x01\x02\xff\xfe not utf8";
  const std::string unclosed = "group-title=\"abc";
  const std::string consecutive = "#EXTINF:-1,A\n#EXTINF:-1,B\n";
  EXPECT_NO_THROW(parseM3uChannelList(empty));
  EXPECT_NO_THROW(parseM3uChannelList(garbage));
  EXPECT_NO_THROW(parseM3uChannelList(unclosed));
  EXPECT_NO_THROW(parseM3uChannelList(consecutive));
}

TEST(M3uChannelParserTest, Benchmark5000ChannelsUnderBudget) {
  std::string m3u = "#EXTM3U\n";
  for (int i = 0; i < 5000; ++i) {
    m3u += "#EXTINF:-1,Channel " + std::to_string(i) + "\n";
    m3u += "http://example.com/" + std::to_string(i) + ".ts\n";
  }
  const auto start = std::chrono::steady_clock::now();
  const auto channels = parseM3uChannelList(m3u);
  const auto elapsed = std::chrono::steady_clock::now() - start;
  EXPECT_EQ(channels.size(), 5000u);
  EXPECT_LT(std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count(), 100);
}

}  // namespace iptv::gui
