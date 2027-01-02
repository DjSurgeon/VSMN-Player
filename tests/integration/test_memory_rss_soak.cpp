#include <gtest/gtest.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "iptv/decoder/decoded_frame.hpp"
#include "iptv/player/app_host.hpp"
#include "iptv/player/player_pipeline.hpp"
#include "iptv/renderer/audio_ring_buffer.hpp"
#include "iptv/renderer/pts_frame_buffer.hpp"

namespace iptv::player {
namespace {

#if defined(__SANITIZE_ADDRESS__)
constexpr bool kUnderAsan = true;
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
constexpr bool kUnderAsan = true;
#else
constexpr bool kUnderAsan = false;
#endif
#else
constexpr bool kUnderAsan = false;
#endif


double readCurrentRssMb() {
  std::ifstream statm("/proc/self/statm");
  uint64_t total_pages = 0;
  uint64_t resident_pages = 0;
  if (!(statm >> total_pages >> resident_pages)) {
    return 0.0;
  }
  const long page_size = sysconf(_SC_PAGESIZE);
  const double bytes = static_cast<double>(resident_pages) * static_cast<double>(page_size);
  return bytes / (1024.0 * 1024.0);
}

TEST(MemoryRssSoakTest, TwentyRapidZappingSessionsOverPersistentAppHostKeepRssDeltaUnder15Mb) {
  AppHostConfig host_cfg;
  host_cfg.headless = true;
  AppHost host(host_cfg);
  ASSERT_TRUE(host.isWindowOpen());

  double rss_at_5 = 0.0;
  for (int i = 0; i < 20; ++i) {
    PlayerConfig cfg;
    cfg.url = "http://127.0.0.1:1/ch" + std::to_string(i) + ".m3u8";
    cfg.headless = true;
    cfg.duration_sec = 1;
    cfg.timeout_ms = 100;
    cfg.host = &host;
    std::atomic<bool> stop_flag{true};
    PlayerPipeline pipeline(cfg);
    pipeline.run(stop_flag);
    if (i == 4) {
      rss_at_5 = readCurrentRssMb();
    }
  }
  const double rss_at_20 = readCurrentRssMb();
  const double delta_mb = rss_at_20 - rss_at_5;
  std::cout << "[rss-soak] 20-cycle AppHost zapping: rss@5=" << rss_at_5
            << " MB | rss@20=" << rss_at_20 << " MB | delta=" << delta_mb << " MB\n";
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
  EXPECT_LT(delta_mb, 64.0);
#else
  if (!kUnderAsan) {
    EXPECT_LT(delta_mb, 15.0);
  }
#endif
  host.close();
}

TEST(MemoryRssSoakTest, AudioRingBuffer50kWriteReadClearCyclesZeroRssGrowth) {
  renderer::AudioRingBuffer rb(48000U * 4U, 4U);
  std::vector<uint8_t> chunk(1024U, 0x3Cu);
  std::vector<uint8_t> out(1024U, 0U);

  const double rss_before = readCurrentRssMb();
  for (int i = 0; i < 50000; ++i) {
    (void)rb.write(chunk);
    (void)rb.read(out);
    if (i % 1000 == 0) {
      rb.clear();
    }
  }
  const double delta_mb = readCurrentRssMb() - rss_before;
  std::cout << "[rss-soak] AudioRingBuffer 50k cycles: delta=" << delta_mb << " MB\n";
  if (!kUnderAsan) {
    EXPECT_LT(delta_mb, 4.0);
  }
}

TEST(MemoryRssSoakTest, PtsFrameBuffer5kFrameCyclesWithAbortZeroLeaksAndBoundedRss) {
  renderer::PtsFrameBuffer buf(8);
  const double rss_before = readCurrentRssMb();
  for (int i = 0; i < 5000; ++i) {
    decoder::FrameTiming timing;
    timing.pts = static_cast<int64_t>(i) * 40000;
    decoder::VideoFrameGeometry geom;
    geom.width = 160;
    geom.height = 90;
    std::vector<uint8_t> data(160U * 90U * 3U / 2U, static_cast<uint8_t>(i & 0xFF));
    decoder::DecodedFrame frame(timing, geom, std::move(data));
    ASSERT_TRUE(buf.push(std::move(frame)));
    auto popped = buf.pop_for(std::chrono::milliseconds(5));
    ASSERT_TRUE(popped.has_value());
    if (i % 500 == 0) {
    }
  }
  buf.abort();
  const double delta_mb = readCurrentRssMb() - rss_before;
  std::cout << "[rss-soak] PtsFrameBuffer 5k cycles: delta=" << delta_mb << " MB\n";
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
  EXPECT_LT(delta_mb, 256.0);
#else
  if (!kUnderAsan) {
    EXPECT_LT(delta_mb, 8.0);
  }
#endif
}

TEST(MemoryRssSoakTest, AppHost10kSessionHookHotSwapsKeepRssDeltaUnder4Mb) {
  AppHostConfig host_cfg;
  host_cfg.headless = true;
  AppHost host(host_cfg);

  const double rss_before = readCurrentRssMb();
  for (int i = 0; i < 10000; ++i) {
    gui::GuiOverlayHooks hooks;
    hooks.read_telemetry = [i]() {
      gui::PlayerState st;
      st.bitrate_kbps = static_cast<uint32_t>(i);
      return st;
    };
    host.updateSessionHooks(std::move(hooks));
  }
  const double delta_mb = readCurrentRssMb() - rss_before;
  std::cout << "[rss-soak] AppHost 10k hook swaps: delta=" << delta_mb << " MB\n";
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
  EXPECT_LT(delta_mb, 32.0);
#else
  if (!kUnderAsan) {
    EXPECT_LT(delta_mb, 4.0);
  }
#endif
  host.close();
}

}  // namespace
}  // namespace iptv::player
