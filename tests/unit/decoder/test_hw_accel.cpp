#include <gtest/gtest.h>

#include "iptv/decoder/ffmpeg_decoder.hpp"
#include "iptv/decoder/hw_accel.hpp"

namespace iptv::decoder {
namespace {

TEST(HwAccelTest, OffModeReturnsInactiveContextWithoutAllocating) {
  HwAccelContext ctx = probeHardwareDecoder(HwAccelMode::Off);
  EXPECT_FALSE(ctx.isActive());
  EXPECT_EQ(ctx.activeMode(), HwAccelMode::Off);
  EXPECT_EQ(ctx.deviceCtx(), nullptr);
}

TEST(HwAccelTest, AutoAndUnavailableModesFallbackGracefullyToCpu) {
  HwAccelContext auto_ctx = probeHardwareDecoder(HwAccelMode::Auto);
  if (auto_ctx.isActive()) {
    EXPECT_NE(auto_ctx.deviceCtx(), nullptr);
    EXPECT_NE(auto_ctx.activeMode(), HwAccelMode::Off);
  } else {
    EXPECT_EQ(auto_ctx.deviceCtx(), nullptr);
    EXPECT_EQ(auto_ctx.activeMode(), HwAccelMode::Off);
  }

  FFmpegDecoder decoder("h264", HwAccelMode::Off);
  EXPECT_EQ(decoder.activeHwAccel(), HwAccelMode::Off);
}

TEST(HwAccelTest, TransferHwFrameRejectsNullPointersSafely) {
  EXPECT_FALSE(transferHwFrameToSoftware(nullptr, nullptr));
}

TEST(HwAccelTest, ModeNamesMatchExpectedStrings) {
  EXPECT_EQ(hwAccelModeName(HwAccelMode::Off), "off");
  EXPECT_EQ(hwAccelModeName(HwAccelMode::Auto), "auto");
  EXPECT_EQ(hwAccelModeName(HwAccelMode::Vaapi), "vaapi");
  EXPECT_EQ(hwAccelModeName(HwAccelMode::Cuda), "cuda");
  EXPECT_EQ(hwAccelModeName(HwAccelMode::VideoToolbox), "videotoolbox");
}

}  // namespace
}  // namespace iptv::decoder
