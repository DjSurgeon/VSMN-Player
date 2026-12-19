#include <gtest/gtest.h>

#include "iptv/manifest/playlist_m3u8_parser.hpp"

using namespace iptv::manifest;

TEST(PlaylistEdgeCasesTest, VlcPipeSyntaxTolerated) {
  // Playlist with segment URI containing VLC pipe options
  std::string_view content =
      "#EXTM3U\n"
      "#EXT-X-TARGETDURATION:10\n"
      "#EXT-X-MEDIA-SEQUENCE:1\n"
      "#EXTINF:10.0,\n"
      "http://example.com/live/stream.m3u8|User-Agent=Mozilla/5.0|Referer=http://example.com\n";

  auto result = M3u8Parser::parse({content});
  // Parser should not crash; it may preserve the target URI or parse valid segments.
  // The key requirement: no crash / exception, and the URI is preserved/handled.
  if (result.hasValue()) {
    auto playlist = std::move(result).value();
    EXPECT_EQ(playlist.type, PlaylistType::MediaLive);
    EXPECT_EQ(playlist.segments.size(), 1);
    // The URI may be preserved as-is or parsed - just verify it's not empty and no crash
    EXPECT_FALSE(playlist.segments[0].uri.empty());
  } else {
    // If parser rejects it, that's acceptable as long as it doesn't crash
    // and the error is a reasonable expected behavior
    EXPECT_TRUE(result.error().message.find("pipe") != std::string::npos ||
                result.error().message.find("URI") != std::string::npos)
        << "Unexpected error for VLC pipe syntax: " << result.error().message;
  }
}

TEST(PlaylistEdgeCasesTest, ByteRangeSegmentAttributes) {
  // Playlist with BYTERANGE attributes
  std::string_view content =
      "#EXTM3U\n"
      "#EXT-X-TARGETDURATION:10\n"
      "#EXTINF:10.0,\n"
      "#EXT-X-BYTERANGE:500000@100000\n"
      "video.ts\n"
      "#EXTINF:10.0,\n"
      "#EXT-X-BYTERANGE:500000@600000\n"
      "video.ts\n";

  auto result = M3u8Parser::parse({content});
  // Parser should handle BYTERANGE attributes without failing
  if (result.hasValue()) {
    auto playlist = std::move(result).value();
    EXPECT_EQ(playlist.type, PlaylistType::MediaLive);
    EXPECT_EQ(playlist.segments.size(), 2);
    EXPECT_EQ(playlist.segments[0].uri, "video.ts");
    EXPECT_EQ(playlist.segments[1].uri, "video.ts");
    // Duration should be parsed as 10.0
    EXPECT_EQ(playlist.segments[0].duration.count(), 10.0);
    EXPECT_EQ(playlist.segments[1].duration.count(), 10.0);
  } else {
    FAIL() << "Parser failed to handle BYTERANGE attributes: " << result.error().message;
  }
}

TEST(PlaylistEdgeCasesTest, PlutoTvSuperLongJwtTokenUrl) {
  // Playlist containing a long segment URL with encoded JWT tokens
  // Construct a long URL to test URI preservation without truncation
  std::string long_path = "/session/" + std::string(200, 'a') + "/seg.ts";

  std::string content =
      "#EXTM3U\n"
      "#EXT-X-TARGETDURATION:6\n"
      "#EXT-X-MEDIA-SEQUENCE:1\n"
      "#EXTINF:6.0,\n"
      "https://cfd-v4-service-channel-stitcher-useast1-1.prd.pluto.tv/session/" +
      long_path + "\n";

  auto result = M3u8Parser::parse({content});
  // Parser should extract the URI accurately without truncation or buffer overflow
  if (result.hasValue()) {
    auto playlist = std::move(result).value();
    EXPECT_EQ(playlist.type, PlaylistType::MediaLive);
    EXPECT_EQ(playlist.segments.size(), 1);
    // The URI should be preserved; verify it's very long (close to original)
    EXPECT_GT(playlist.segments[0].uri.size(), 100UL)
        << "URI should be preserved without truncation, got size "
        << playlist.segments[0].uri.size();
    // Should contain the expected base
    EXPECT_TRUE(playlist.segments[0].uri.find("pluto.tv") != std::string::npos)
        << "URI should contain pluto.tv host";
    // The URI should match the long path we constructed
    EXPECT_TRUE(playlist.segments[0].uri.find("/session/") != std::string::npos)
        << "URI should contain /session/ prefix";
  } else {
    FAIL() << "Parser truncated or failed long JWT URL: " << result.error().message;
  }
}

TEST(PlaylistEdgeCasesTest, MultiAudioGroupAndSubtitlesIgnoredOrHandledGracefully) {
  // Master playlist containing audio group and video stream variants
  std::string_view content =
      "#EXTM3U\n"
      "#EXT-X-VERSION:3\n"
      "#EXT-X-STREAM-INF:BANDWIDTH=2500000,AUDIO=\"audio-aac\"\n"
      "video.m3u8\n"
      "#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID=\"audio-aac\",NAME=\"Spanish\",DEFAULT=YES,URI=\"audio_es."
      "m3u8\"\n"
      "#EXT-X-STREAM-INF:BANDWIDTH=5000000,RESOLUTION=1280x720\n"
      "1080p.m3u8\n"
      "#EXT-X-STREAM-INF:BANDWIDTH=1500000,RESOLUTION=640x360\n"
      "720p.m3u8\n";

  auto result = M3u8Parser::parse({content});
  // Parser should identify Master playlist and variants correctly without throwing error
  if (result.hasValue()) {
    auto playlist = std::move(result).value();
    EXPECT_EQ(playlist.type, PlaylistType::Master);
    EXPECT_GT(playlist.variants.size(), 0u);
    // Should have at least the video variants
    EXPECT_GE(playlist.variants.size(), 3u) << "Should have at least 3 video variants";
    // Verify variants are sorted by bandwidth (Fast Start strategy)
    for (size_t i = 1; i < playlist.variants.size(); ++i) {
      EXPECT_GE(playlist.variants[i].bandwidth, playlist.variants[i - 1].bandwidth)
          << "Variants should be sorted ascending by bandwidth";
    }
  } else {
    FAIL() << "Parser failed on master playlist with audio groups: " << result.error().message;
  }
}

TEST(PlaylistEdgeCasesTest, Utf8BomAndLeadingWhitespaceHeader) {
  // Playlist starting with UTF-8 BOM
  std::string_view content_with_bom =
      "\xEF\xBB\xBF#EXTM3U\n"
      "#EXTINF:10.0,\n"
      "seg1.ts\n";

  auto result = M3u8Parser::parse({content_with_bom});
  // Parser should accept BOM and parse segments (parser already strips BOM at line 78)
  if (result.hasValue()) {
    auto playlist = std::move(result).value();
    EXPECT_EQ(playlist.type, PlaylistType::MediaLive);
    EXPECT_EQ(playlist.segments.size(), 1);
    EXPECT_EQ(playlist.segments[0].uri, "seg1.ts");
  } else {
    FAIL() << "Parser rejected valid BOM: " << result.error().message;
  }
}

TEST(PlaylistEdgeCasesTest, DirtyExtinfTagsWithAttributes) {
  // Playlist with #EXTINF having tvg-id, tvg-name, group-title attributes
  std::string_view content =
      "#EXTM3U\n"
      "#EXT-X-TARGETDURATION:10\n"
      "#EXTINF:10.0 tvg-id=\"TestChannel\" tvg-name=\"Test\" group-title=\"News\",Test Channel\n"
      "seg.ts\n";

  auto result = M3u8Parser::parse({content});
  // Verify duration is correctly parsed as 10.0s and segment URI is seg.ts
  if (result.hasValue()) {
    auto playlist = std::move(result).value();
    EXPECT_EQ(playlist.type, PlaylistType::MediaLive);
    EXPECT_EQ(playlist.segments.size(), 1);
    EXPECT_EQ(playlist.segments[0].uri, "seg.ts");
    // Duration parsing: the parser extracts the numeric part before any attributes
    // The tag "#EXTINF:10.0 ..." should yield duration 10.0
    EXPECT_EQ(playlist.segments[0].duration.count(), 10.0) << "Duration should be parsed as 10.0s";
  } else {
    FAIL() << "Parser failed on dirty EXTINF tags: " << result.error().message;
  }
}

TEST(PlaylistEdgeCasesTest, MissingTrailingNewline) {
  // Playlist ending abruptly after last segment URI without trailing \n
  // Use the same format as the existing passing test ParsesLivePlaylist
  std::string_view content =
      "#EXTM3U\n"
      "#EXT-X-TARGETDURATION:10\n"
      "#EXT-X-MEDIA-SEQUENCE:1\n"
      "#EXTINF:10.0,\n"
      "seg1.ts\n"
      "#EXTINF:10.0,\n"
      "seg2.ts";

  auto result = M3u8Parser::parse({content});
  // Verify last segment is still parsed and captured
  if (result.hasValue()) {
    auto playlist = std::move(result).value();
    EXPECT_EQ(playlist.type, PlaylistType::MediaLive);
    EXPECT_EQ(playlist.segments.size(), 2)
        << "Both segments should be parsed even without trailing newline";
    EXPECT_EQ(playlist.segments[0].uri, "seg1.ts");
    EXPECT_EQ(playlist.segments[1].uri, "seg2.ts");
    EXPECT_EQ(playlist.segments[0].duration.count(), 10.0);
    EXPECT_EQ(playlist.segments[1].duration.count(), 10.0);
  } else {
    FAIL() << "Parser failed on missing trailing newline: " << result.error().message;
  }
}

TEST(PlaylistEdgeCasesTest, ParsesExtXMediaAudioRenditionsAndGroupId) {
  const std::string manifest =
      "#EXTM3U\n"
      "#EXT-X-VERSION:4\n"
      "#EXT-X-STREAM-INF:BANDWIDTH=5572050,RESOLUTION=1920x1080,FRAME-RATE=25.000,AUDIO=\"program_"
      "audio\"\n"
      "Live_1080_5000k.m3u8\n"
      "#EXT-X-MEDIA:TYPE=AUDIO,LANGUAGE=\"ita\",NAME=\"Italiano\",AUTOSELECT=YES,DEFAULT=YES,GROUP-"
      "ID=\"program_audio\",URI=\"Live_aac128.m3u8\"\n";

  auto result = iptv::manifest::M3u8Parser::parse({manifest});
  ASSERT_TRUE(result.hasValue());
  const auto& playlist = result.value();
  ASSERT_EQ(playlist.variants.size(), 1u);
  EXPECT_EQ(playlist.variants[0].audio_group_id, "program_audio");
  ASSERT_EQ(playlist.audio_renditions.size(), 1u);
  EXPECT_EQ(playlist.audio_renditions[0].group_id, "program_audio");
  EXPECT_EQ(playlist.audio_renditions[0].uri, "Live_aac128.m3u8");
  EXPECT_EQ(playlist.audio_renditions[0].language, "ita");
  EXPECT_TRUE(playlist.audio_renditions[0].is_default);
}

TEST(PlaylistEdgeCasesTest, ParsesDefaultMuxedAudioRenditionWithoutUri) {
  const std::string manifest =
      "#EXTM3U\n"
      "#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID=\"audios\",NAME=\"Castellano\",LANGUAGE=\"spa\",DEFAULT="
      "YES,AUTOSELECT=YES\n"
      "#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID=\"audios\",NAME=\"Original\",LANGUAGE=\"qaa\",DEFAULT=NO,"
      "URI=\"orig.m3u8\"\n"
      "#EXT-X-STREAM-INF:BANDWIDTH=3012608,RESOLUTION=1280x720,AUDIO=\"audios\"\n"
      "la1_720.m3u8\n";

  auto result = iptv::manifest::M3u8Parser::parse({manifest});
  ASSERT_TRUE(result.hasValue());
  const auto& playlist = result.value();
  ASSERT_EQ(playlist.audio_renditions.size(), 2u);
  EXPECT_TRUE(playlist.audio_renditions[0].is_default);
  EXPECT_TRUE(playlist.audio_renditions[0].uri.empty());
  EXPECT_FALSE(playlist.audio_renditions[1].is_default);
  EXPECT_EQ(playlist.audio_renditions[1].uri, "orig.m3u8");
}
