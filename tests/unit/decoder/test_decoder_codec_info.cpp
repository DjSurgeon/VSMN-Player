#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "decoder/decoder_frame_fixture.hpp"
#include "iptv/decoder/codec_info.hpp"

using namespace iptv::decoder;
using ::testing::_;
using ::testing::Return;

namespace {

CodecInfo makeVideoCodecInfo() {
  return CodecInfo(
      CodecIdentity{
          .name = "h264", .profile = "High", .bitrate = 4500000, .hardware_accelerated = true},
      VideoCodecParameters{.width = 1920, .height = 1080, .fps = 50.0});
}

CodecInfo makeAudioCodecInfo() {
  return CodecInfo(
      CodecIdentity{
          .name = "aac", .profile = "LC", .bitrate = 128000, .hardware_accelerated = false},
      AudioCodecParameters{.sample_rate = 48000, .channels = 2});
}

}  // namespace

TEST(DecoderCodecInfoTest, CodecInfoMovesAcrossOwnershipBoundary) {
  CodecInfo source = makeVideoCodecInfo();

  CodecInfo sink(std::move(source));
  EXPECT_EQ(sink.name, "h264");
  EXPECT_EQ(sink.width, 1920);

  CodecInfo replacement = makeAudioCodecInfo();
  sink = std::move(replacement);
  EXPECT_EQ(sink.name, "aac");
  EXPECT_EQ(sink.sample_rate, 48000);
  EXPECT_EQ(sink.width, 0);
}

TEST(DecoderCodecInfoTest, VideoCodecInfoConstructorLeavesAudioParametersZeroed) {
  const CodecInfo info = makeVideoCodecInfo();

  // The video constructor takes no audio parameters at all, so the audio group is zero rather than
  // whatever the caller last happened to have lying around.
  EXPECT_EQ(info.sample_rate, 0);
  EXPECT_EQ(info.channels, 0);
}

TEST(DecoderCodecInfoTest, AudioCodecInfoConstructorLeavesVideoParametersZeroed) {
  const CodecInfo info = makeAudioCodecInfo();

  EXPECT_EQ(info.width, 0);
  EXPECT_EQ(info.height, 0);
  EXPECT_DOUBLE_EQ(info.fps, 0.0);
}
