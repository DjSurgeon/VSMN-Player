#include <gtest/gtest.h>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "iptv/demux/ts_demuxer.hpp"

TEST(TsDemuxerTest, DemuxResultHasRequiredFields) {
  // Just verify the struct layout is correct for the refactored code
  iptv::demux::DemuxResult result;
  EXPECT_EQ(result.video_stream_index, -1);
  EXPECT_EQ(result.audio_stream_index, -1);
  EXPECT_EQ(result.video_codec, "");
  EXPECT_EQ(result.audio_codec, "");
}

TEST(TsDemuxerTest, EmptySpanReturnsEmptyDemuxResult) {
  iptv::demux::TsDemuxer demuxer;
  auto result = demuxer.demuxExtended(std::span<const uint8_t>{});
  EXPECT_TRUE(result.packets.empty());
  EXPECT_EQ(result.video_stream_index, -1);
  EXPECT_EQ(result.audio_stream_index, -1);
  EXPECT_TRUE(result.video_codec.empty());
  EXPECT_TRUE(result.audio_codec.empty());
}

TEST(TsDemuxerTest, BackwardCompatibleDemuxWorksOnEmptySpan) {
  iptv::demux::TsDemuxer demuxer;
  int video_idx = -1, audio_idx = -1;
  auto packets = demuxer.demux(std::span<const uint8_t>{}, &video_idx, &audio_idx);
  EXPECT_TRUE(packets.empty());
  EXPECT_EQ(video_idx, -1);
  EXPECT_EQ(audio_idx, -1);
}

TEST(TsDemuxerTest, EmptySpanResultHasNoPacketsOrStreams) {
  iptv::demux::TsDemuxer demuxer;
  iptv::demux::DemuxResult result;
  result = demuxer.demuxExtended(std::span<const uint8_t>{});
  EXPECT_EQ(result.video_stream_index, -1);
  EXPECT_EQ(result.audio_stream_index, -1);
  EXPECT_TRUE(result.video_codec.empty());
  EXPECT_TRUE(result.audio_codec.empty());
  EXPECT_TRUE(result.packets.empty());
}

TEST(TsDemuxerTest, HandlesId3v2PrefixedEmptyPayloadSafely) {
  iptv::demux::TsDemuxer demuxer;
  // Valid 10-byte ID3v2.4 header declaring 0 payload bytes
  std::vector<uint8_t> id3_only = {'I', 'D', '3', 4, 0, 0, 0, 0, 0, 0};
  auto result = demuxer.demuxExtended(std::span<const uint8_t>{id3_only});
  EXPECT_TRUE(result.packets.empty());
  EXPECT_EQ(result.audio_stream_index, -1);
}
