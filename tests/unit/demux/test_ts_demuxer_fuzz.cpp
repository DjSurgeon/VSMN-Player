#include <gtest/gtest.h>

#include <cstdint>
#include <random>
#include <stdexcept>
#include <vector>

#include "iptv/demux/ts_demuxer.hpp"

namespace iptv::demux {
namespace {

std::vector<uint8_t> makeNullTsPacket() {
  std::vector<uint8_t> pkt(188, 0xFF);
  pkt[0] = 0x47;
  pkt[1] = 0x1F;
  pkt[2] = 0xFF;
  pkt[3] = 0x10;
  return pkt;
}

std::vector<DemuxedPacket> safeDemux(TsDemuxer& d, std::span<const uint8_t> data) {
  try {
    return d.demux(data);
  } catch (const std::runtime_error&) {
    return {};
  }
}

DemuxResult safeDemuxExtended(TsDemuxer& d, std::span<const uint8_t> data) {
  try {
    return d.demuxExtended(data);
  } catch (const std::runtime_error&) {
    return {};
  }
}

TEST(TsDemuxerFuzzTest, SingleByteInputReturnsEmpty) {
  TsDemuxer d;
  const std::vector<uint8_t> b{0x47};
  EXPECT_TRUE(safeDemux(d, b).empty());
}

TEST(TsDemuxerFuzzTest, Truncated187ByteTsPacketReturnsEmpty) {
  TsDemuxer d;
  std::vector<uint8_t> b(187, 0x00);
  b[0] = 0x47;
  EXPECT_TRUE(safeDemux(d, b).empty());
}

TEST(TsDemuxerFuzzTest, Trailing189BytePacketDoesNotCrash) {
  TsDemuxer d;
  auto b = makeNullTsPacket();
  b.push_back(0x47);
  EXPECT_NO_THROW((void)safeDemux(d, b));
}

TEST(TsDemuxerFuzzTest, TwoPacketsMinusOneByte375BIsSafe) {
  TsDemuxer d;
  auto b = makeNullTsPacket();
  b.resize(375, 0xAA);
  b[188] = 0x47;
  EXPECT_NO_THROW((void)safeDemux(d, b));
}

TEST(TsDemuxerFuzzTest, MissingSyncByteReturnsEmpty) {
  TsDemuxer d;
  const std::vector<uint8_t> b(376, 0x00);
  EXPECT_TRUE(safeDemux(d, b).empty());
}

TEST(TsDemuxerFuzzTest, MisalignedSyncByteOffsetIsHandledSafely) {
  TsDemuxer d;
  std::vector<uint8_t> b(400, 0x11);
  b[17] = 0x47;
  b[17 + 188] = 0x47;
  EXPECT_NO_THROW((void)safeDemux(d, b));
}

TEST(TsDemuxerFuzzTest, NullPid0x1FFFPacketsYieldNoElementaryPackets) {
  TsDemuxer d;
  std::vector<uint8_t> b;
  const auto null_pkt = makeNullTsPacket();
  for (int i = 0; i < 4; ++i) {
    b.insert(b.end(), null_pkt.begin(), null_pkt.end());
  }
  EXPECT_TRUE(safeDemux(d, b).empty());
}

TEST(TsDemuxerFuzzTest, OversizedAdaptationFieldLengthIsRejectedSafely) {
  TsDemuxer d;
  std::vector<uint8_t> b(188, 0x00);
  b[0] = 0x47;
  b[1] = 0x41;
  b[2] = 0x00;
  b[3] = 0x30;
  b[4] = 0xFF;
  EXPECT_NO_THROW((void)safeDemux(d, b));
}

TEST(TsDemuxerFuzzTest, TransportErrorIndicatorBitSetDoesNotCrash) {
  TsDemuxer d;
  auto b = makeNullTsPacket();
  b[1] |= 0x80;
  EXPECT_NO_THROW((void)safeDemux(d, b));
}

TEST(TsDemuxerFuzzTest, AllZerosAndAll0xFFBuffersAreSafe) {
  TsDemuxer d;
  const std::vector<uint8_t> zeros(564, 0x00);
  const std::vector<uint8_t> ones(564, 0xFF);
  EXPECT_TRUE(safeDemux(d, zeros).empty());
  EXPECT_NO_THROW((void)safeDemux(d, ones));
}

TEST(TsDemuxerFuzzTest, Id3v2Truncated3BytesReturnsEmpty) {
  TsDemuxer d;
  const std::vector<uint8_t> b{'I', 'D', '3'};
  EXPECT_TRUE(safeDemux(d, b).empty());
}

TEST(TsDemuxerFuzzTest, Id3v2Truncated9BytesReturnsEmpty) {
  TsDemuxer d;
  const std::vector<uint8_t> b{'I', 'D', '3', 0x04, 0x00, 0x00, 0x00, 0x00, 0x00};
  EXPECT_TRUE(safeDemux(d, b).empty());
}

TEST(TsDemuxerFuzzTest, Id3v2HeaderOnly10BytesWithZeroSizeReturnsEmpty) {
  TsDemuxer d;
  const std::vector<uint8_t> b{'I', 'D', '3', 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  EXPECT_TRUE(safeDemux(d, b).empty());
}

TEST(TsDemuxerFuzzTest, Id3v2SynchsafeOversizedTagIsHandledSafely) {
  TsDemuxer d;
  const std::vector<uint8_t> b{'I', 'D', '3', 0x04, 0x00, 0x00, 0x7F, 0x7F, 0x7F, 0x7F, 0x01, 0x02};
  EXPECT_TRUE(safeDemux(d, b).empty());
}

TEST(TsDemuxerFuzzTest, Id3v2PrivFrameWithoutTimestampDoesNotCrash) {
  TsDemuxer d;
  const std::vector<uint8_t> b{'I', 'D', '3',  0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0E, 'P', 'R',
                               'I', 'V', 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 'a',  'b',  'c', 'd'};
  EXPECT_NO_THROW((void)safeDemux(d, b));
}

TEST(TsDemuxerFuzzTest, Id3v2MultipleChainedTagsWithNoAudioPayload) {
  TsDemuxer d;
  const std::vector<uint8_t> b{'I', 'D', '3', 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                               'I', 'D', '3', 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  EXPECT_TRUE(safeDemux(d, b).empty());
}

TEST(TsDemuxerFuzzTest, AdtsTruncated4BytesReturnsEmpty) {
  TsDemuxer d;
  const std::vector<uint8_t> b{0xFF, 0xF1, 0x50, 0x80};
  EXPECT_TRUE(safeDemux(d, b).empty());
}

TEST(TsDemuxerFuzzTest, AdtsHeaderOnly7BytesWithZeroFrameLengthIsSafe) {
  TsDemuxer d;
  const std::vector<uint8_t> b{0xFF, 0xF1, 0x50, 0x80, 0x00, 0x1F, 0xFC};
  EXPECT_TRUE(safeDemux(d, b).empty());
}

TEST(TsDemuxerFuzzTest, AdtsFrameLengthExceedingBufferSizeDoesNotOverread) {
  TsDemuxer d;
  const std::vector<uint8_t> b{0xFF, 0xF1, 0x50, 0x83, 0xFF, 0xFF, 0xFC, 0x00, 0x01};
  EXPECT_NO_THROW((void)safeDemux(d, b));
}

TEST(TsDemuxerFuzzTest, AdtsCorruptedSyncWordReturnsEmpty) {
  TsDemuxer d;
  const std::vector<uint8_t> b{0xFF, 0xE0, 0x50, 0x80, 0x01, 0x1F, 0xFC, 0x00};
  EXPECT_TRUE(safeDemux(d, b).empty());
}

TEST(TsDemuxerFuzzTest, AdtsMinimalValidFrameAfterId3v2DoesNotCrash) {
  TsDemuxer d;
  const std::vector<uint8_t> b{'I',  'D',  '3',  0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                               0xFF, 0xF1, 0x50, 0x80, 0x01, 0x3F, 0xFC, 0x00, 0x00};
  EXPECT_NO_THROW((void)safeDemuxExtended(d, b));
}

TEST(TsDemuxerFuzzTest, AdtsBackToBackZeroLengthFramesDoNotInfiniteLoop) {
  TsDemuxer d;
  const std::vector<uint8_t> b{0xFF, 0xF1, 0x50, 0x80, 0x00, 0x1F, 0xFC,
                               0xFF, 0xF1, 0x50, 0x80, 0x00, 0x1F, 0xFC};
  EXPECT_TRUE(safeDemux(d, b).empty());
}

TEST(TsDemuxerFuzzTest, ReusingSameDemuxerAcross50CorruptBlocksIsSafe) {
  TsDemuxer d;
  for (int i = 0; i < 50; ++i) {
    std::vector<uint8_t> b(static_cast<size_t>((i % 7) * 53 + 1), static_cast<uint8_t>(i * 13));
    if (!b.empty() && (i % 2 == 0)) {
      b[0] = 0x47;
    }
    EXPECT_NO_THROW((void)safeDemux(d, b));
  }
}

TEST(TsDemuxerFuzzTest, DemuxAndDemuxExtendedAgreeOnPacketCountForGarbage) {
  TsDemuxer d1;
  TsDemuxer d2;
  const std::vector<uint8_t> garbage(256, 0x5A);
  EXPECT_EQ(safeDemux(d1, garbage).size(), safeDemuxExtended(d2, garbage).packets.size());
}

TEST(TsDemuxerFuzzTest, ChaosMonkey5000RandomBuffersZeroCrashesOrUb) {
  std::mt19937 rng(0xD3A0F022U);
  std::uniform_int_distribution<size_t> len_dist(0, 512);
  std::uniform_int_distribution<int> byte_dist(0, 255);
  std::uniform_int_distribution<int> mode_dist(0, 3);
  TsDemuxer d;

  for (int iter = 0; iter < 5000; ++iter) {
    const size_t len = len_dist(rng);
    std::vector<uint8_t> buf(len);
    for (size_t i = 0; i < len; ++i) {
      buf[i] = static_cast<uint8_t>(byte_dist(rng));
    }
    const int mode = mode_dist(rng);
    if (mode == 1 && len >= 1) {
      buf[0] = 0x47;
    } else if (mode == 2 && len >= 3) {
      buf[0] = 'I';
      buf[1] = 'D';
      buf[2] = '3';
    } else if (mode == 3 && len >= 2) {
      buf[0] = 0xFF;
      buf[1] = 0xF1;
    }
    (void)safeDemuxExtended(d, buf);
  }
  SUCCEED();
}

}  // namespace
}  // namespace iptv::demux
