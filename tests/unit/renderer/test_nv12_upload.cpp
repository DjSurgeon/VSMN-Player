#include <gtest/gtest.h>

#include <chrono>
#include <climits>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <random>
#include <vector>

#include "iptv/decoder/decoded_frame.hpp"
#include "iptv/renderer/nv12_layout.hpp"
#include "iptv/renderer/yuv_texture_manager.hpp"

namespace iptv::renderer {
namespace {

TEST(Nv12UploadTest, ComputesExact1080pAnd4KNv12PlaneLayouts) {
  const auto fhd = computeNv12PlaneLayout(1920, 1080);
  EXPECT_TRUE(fhd.valid);
  EXPECT_EQ(fhd.y_size, 1920U * 1080U);
  EXPECT_EQ(fhd.uv_size, 960U * 540U * 2U);
  EXPECT_EQ(fhd.total_size, 1920U * 1080U * 3U / 2U);
  EXPECT_EQ(fhd.uv_width, 960);
  EXPECT_EQ(fhd.uv_height, 540);

  const auto uhd = computeNv12PlaneLayout(3840, 2160);
  EXPECT_TRUE(uhd.valid);
  EXPECT_EQ(uhd.y_size, 3840U * 2160U);
  EXPECT_EQ(uhd.uv_size, 1920U * 1080U * 2U);
  EXPECT_EQ(uhd.total_size, 3840U * 2160U * 3U / 2U);

  const auto tiny = computeNv12PlaneLayout(2, 2);
  EXPECT_TRUE(tiny.valid);
  EXPECT_EQ(tiny.total_size, 6U);
}

TEST(Nv12UploadTest, RejectsZeroNegativeOddAndOverflowDimensions) {
  EXPECT_FALSE(computeNv12PlaneLayout(0, 1080).valid);
  EXPECT_FALSE(computeNv12PlaneLayout(1920, 0).valid);
  EXPECT_FALSE(computeNv12PlaneLayout(-1920, 1080).valid);
  EXPECT_FALSE(computeNv12PlaneLayout(1920, -1080).valid);
  EXPECT_FALSE(computeNv12PlaneLayout(1921, 1080).valid);
  EXPECT_FALSE(computeNv12PlaneLayout(1920, 1081).valid);
  EXPECT_FALSE(computeNv12PlaneLayout(INT_MAX, INT_MAX).valid);
  EXPECT_FALSE(computeNv12PlaneLayout(32768, 32768).valid);
}

TEST(Nv12UploadTest, SplitNv12BufferZeroCopyPointersAndTruncatedRejection) {
  const auto layout = computeNv12PlaneLayout(64, 32);
  ASSERT_TRUE(layout.valid);
  std::vector<uint8_t> buf(layout.total_size, 0x5Au);

  const auto views = splitNv12Buffer(buf, 64, 32);
  ASSERT_TRUE(views.valid);
  EXPECT_EQ(views.y.data(), buf.data());
  EXPECT_EQ(views.y.size(), layout.y_size);
  EXPECT_EQ(views.uv.data(), buf.data() + layout.y_size);
  EXPECT_EQ(views.uv.size(), layout.uv_size);

  const std::span<const uint8_t> truncated(buf.data(), layout.total_size - 1);
  EXPECT_FALSE(splitNv12Buffer(truncated, 64, 32).valid);
  EXPECT_FALSE(splitNv12Buffer({}, 64, 32).valid);

  YuvTextureManager mgr;
  EXPECT_FALSE(mgr.isNv12Active());
  EXPECT_THROW(mgr.uploadNv12(0, 0, {}, {}), std::invalid_argument);
  EXPECT_THROW(mgr.uploadNv12(64, 32, views.y.subspan(0, 10), views.uv), std::invalid_argument);
}

TEST(Nv12UploadTest, ChaosMonkeyRandomDimensionsAndCorruptedBuffersNeverCrashOrOverflow) {
  std::mt19937 rng(0xC0FFEE42U);
  std::uniform_int_distribution<int> dim_dist(-1024, 20000);
  std::uniform_int_distribution<std::size_t> size_dist(0, 4096);
  std::vector<uint8_t> scratch(4096, 0xA5u);

  for (int i = 0; i < 2000; ++i) {
    const int w = dim_dist(rng);
    const int h = dim_dist(rng);
    const std::size_t sz = size_dist(rng);
    const auto layout = computeNv12PlaneLayout(w, h);
    const auto views = splitNv12Buffer(std::span<const uint8_t>(scratch.data(), sz), w, h);
    if (views.valid) {
      EXPECT_TRUE(layout.valid);
      EXPECT_GE(sz, layout.total_size);
      EXPECT_EQ(views.y.size(), layout.y_size);
      EXPECT_EQ(views.uv.size(), layout.uv_size);
    }
  }
}

TEST(Nv12UploadTest, Benchmark4K60FpsNv12ZeroCopySliceVsCpuPlaneCopy) {
  constexpr int kW = 3840;
  constexpr int kH = 2160;
  constexpr int kFrames = 60;
  const auto layout = computeNv12PlaneLayout(kW, kH);
  ASSERT_TRUE(layout.valid);

  std::vector<uint8_t> nv12_buf(layout.total_size, 0x7Fu);
  std::vector<uint8_t> cpu_copy(layout.total_size, 0);

  const auto t0 = std::chrono::steady_clock::now();
  std::size_t checksum_nv12 = 0;
  for (int i = 0; i < kFrames; ++i) {
    const auto views = splitNv12Buffer(nv12_buf, kW, kH);
    ASSERT_TRUE(views.valid);
    checksum_nv12 += views.y[0] + views.uv[0];
  }
  const auto t1 = std::chrono::steady_clock::now();

  std::size_t checksum_cpu = 0;
  for (int i = 0; i < kFrames; ++i) {
    std::memcpy(cpu_copy.data(), nv12_buf.data(), layout.total_size);
    checksum_cpu += cpu_copy[0] + cpu_copy[layout.y_size];
  }
  const auto t2 = std::chrono::steady_clock::now();

  const double nv12_ms =
      std::chrono::duration<double, std::milli>(t1 - t0).count() / static_cast<double>(kFrames);
  const double cpu_ms =
      std::chrono::duration<double, std::milli>(t2 - t1).count() / static_cast<double>(kFrames);
  std::cout << "[bench 4K 60fps] NV12 zero-copy slice: " << nv12_ms
            << " ms/frame | CPU full copy: " << cpu_ms << " ms/frame\n";
  EXPECT_EQ(checksum_nv12, checksum_cpu);
  EXPECT_LT(nv12_ms, 1.0);
}

}  // namespace
}  // namespace iptv::renderer
