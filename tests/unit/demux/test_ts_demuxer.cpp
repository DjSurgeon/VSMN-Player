#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <random>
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

namespace {

std::vector<uint8_t> buildId3v24Tag(const std::string& frame_id,
                                    const std::vector<uint8_t>& frame_payload) {
  std::vector<uint8_t> tag;
  const uint32_t frame_sz = static_cast<uint32_t>(frame_payload.size());
  const uint32_t body_sz = 10u + frame_sz;
  tag.insert(tag.end(), {'I', 'D', '3', 4, 0, 0});
  tag.push_back(static_cast<uint8_t>((body_sz >> 21) & 0x7F));
  tag.push_back(static_cast<uint8_t>((body_sz >> 14) & 0x7F));
  tag.push_back(static_cast<uint8_t>((body_sz >> 7) & 0x7F));
  tag.push_back(static_cast<uint8_t>(body_sz & 0x7F));
  tag.insert(tag.end(), frame_id.begin(), frame_id.end());
  tag.push_back(static_cast<uint8_t>((frame_sz >> 21) & 0x7F));
  tag.push_back(static_cast<uint8_t>((frame_sz >> 14) & 0x7F));
  tag.push_back(static_cast<uint8_t>((frame_sz >> 7) & 0x7F));
  tag.push_back(static_cast<uint8_t>(frame_sz & 0x7F));
  tag.push_back(0);
  tag.push_back(0);
  tag.insert(tag.end(), frame_payload.begin(), frame_payload.end());
  return tag;
}

std::vector<uint8_t> buildRfc8216PrivTimestampTag(uint64_t pts_90khz) {
  const std::string owner = "com.apple.streaming.transportStreamTimestamp";
  std::vector<uint8_t> payload(owner.begin(), owner.end());
  payload.push_back(0);
  for (int shift = 56; shift >= 0; shift -= 8) {
    payload.push_back(static_cast<uint8_t>((pts_90khz >> shift) & 0xFF));
  }
  return buildId3v24Tag("PRIV", payload);
}

std::vector<uint8_t> makeSilentAdtsFrames(size_t count) {
  static constexpr uint8_t kAdtsFrame[14] = {0xFF, 0xF1, 0x4C, 0x80, 0x01, 0xDF, 0xFC,
                                             0x21, 0x10, 0x04, 0x60, 0x8C, 0x1C, 0x00};
  std::vector<uint8_t> out;
  out.reserve(count * sizeof(kAdtsFrame));
  for (size_t i = 0; i < count; ++i) {
    out.insert(out.end(), std::begin(kAdtsFrame), std::end(kAdtsFrame));
  }
  return out;
}

}  // namespace

TEST(TsDemuxerTest, ExtractsRfc8216Id3PrivTimestampAndAdtsFrames) {
  iptv::demux::TsDemuxer demuxer;
  auto buf = buildRfc8216PrivTimestampTag(900000ULL);
  auto adts = makeSilentAdtsFrames(4);
  buf.insert(buf.end(), adts.begin(), adts.end());

  auto res = demuxer.demuxExtended(std::span<const uint8_t>{buf});
  EXPECT_GE(res.audio_stream_index, 0);
  EXPECT_EQ(res.audio_codec, "aac");
  ASSERT_FALSE(res.packets.empty());
  EXPECT_EQ(res.packets[0].pts, 10000000LL);
}

TEST(TsDemuxerTest, HandlesConsecutiveId3v2TagsBeforeAdts) {
  iptv::demux::TsDemuxer demuxer;
  auto buf = buildId3v24Tag("TXXX", {'t', 'e', 's', 't'});
  auto priv = buildRfc8216PrivTimestampTag(450000ULL);
  auto adts = makeSilentAdtsFrames(3);
  buf.insert(buf.end(), priv.begin(), priv.end());
  buf.insert(buf.end(), adts.begin(), adts.end());

  auto res = demuxer.demuxExtended(std::span<const uint8_t>{buf});
  EXPECT_GE(res.audio_stream_index, 0);
  ASSERT_FALSE(res.packets.empty());
  EXPECT_EQ(res.packets[0].pts, 5000000LL);
}

TEST(TsDemuxerTest, ChaosMonkeyFuzzingTruncatedId3AndRandomGarbage) {
  iptv::demux::TsDemuxer demuxer;
  std::mt19937 rng(0xC0FFEE);
  std::uniform_int_distribution<int> byte_dist(0, 255);
  std::uniform_int_distribution<size_t> len_dist(1, 2048);

  std::vector<std::vector<uint8_t>> hostile = {
      {'I', 'D', '3'},
      {'I', 'D', '3', 4, 0, 0, 0, 0},
      {'I', 'D', '3', 4, 0, 0, 0x7F, 0x7F, 0x7F, 0x7F, 0xFF, 0xF1},
      {0x47, 0x40, 0x00, 0x10},
  };
  for (int i = 0; i < 60; ++i) {
    std::vector<uint8_t> noise(len_dist(rng));
    for (auto& b : noise) {
      b = static_cast<uint8_t>(byte_dist(rng));
    }
    if (i % 5 == 0 && noise.size() >= 188) {
      noise[0] = 0x47;
    }
    hostile.push_back(std::move(noise));
  }

  for (const auto& payload : hostile) {
    try {
      (void)demuxer.demuxExtended(std::span<const uint8_t>{payload});
    } catch (const std::exception&) {
    }
  }
  SUCCEED();
}

TEST(TsDemuxerTest, BenchmarkId3AdtsDemuxLatencyUnderBudget) {
  iptv::demux::TsDemuxer demuxer;
  auto buf = buildRfc8216PrivTimestampTag(90000ULL);
  auto adts = makeSilentAdtsFrames(4);
  buf.insert(buf.end(), adts.begin(), adts.end());

  constexpr int kIterations = 100;
  auto start = std::chrono::steady_clock::now();
  for (int i = 0; i < kIterations; ++i) {
    auto res = demuxer.demuxExtended(std::span<const uint8_t>{buf});
    ASSERT_FALSE(res.packets.empty());
  }
  auto elapsed_us = std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now() - start)
                        .count();
  const double avg_ms = static_cast<double>(elapsed_us) / (1000.0 * kIterations);
  EXPECT_LT(avg_ms, 5.0) << "Average ID3+ADTS demux latency too high: " << avg_ms << " ms";
}
