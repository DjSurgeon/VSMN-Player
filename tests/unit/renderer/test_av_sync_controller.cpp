#include "iptv/renderer/av_sync_controller.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <thread>
#include <vector>

using namespace iptv::renderer;

TEST(AVSyncControllerTest, DefaultStateInSync) {
  AVSyncController controller;
  EXPECT_TRUE(controller.isSynchronized());
  EXPECT_EQ(controller.calculateSyncErrorMs(), 0);
  EXPECT_DOUBLE_EQ(controller.getAudioSpeedRatio(), 1.0);
}

TEST(AVSyncControllerTest, ToleranceWindowAcceptsSmallDrift) {
  AVSyncController controller(100, 50, 200, 1000);

  controller.updateAudioPts(1000);
  controller.updateVideoPts(1080);  // +80ms drift (within 100ms tolerance)

  EXPECT_EQ(controller.calculateSyncErrorMs(), 80);
  EXPECT_TRUE(controller.isSynchronized());
  EXPECT_DOUBLE_EQ(controller.getAudioSpeedRatio(), 1.0);
  EXPECT_FALSE(controller.shouldDropVideoFrame(1080));
}

TEST(AVSyncControllerTest, PositiveDriftSpeedsUpAudio) {
  AVSyncController controller(100, 50, 200, 1000);

  controller.updateAudioPts(1000);
  controller.updateVideoPts(1150);  // +150ms drift (exceeds +100ms tolerance)

  EXPECT_EQ(controller.calculateSyncErrorMs(), 150);
  EXPECT_FALSE(controller.isSynchronized());
  EXPECT_DOUBLE_EQ(controller.getAudioSpeedRatio(), 1.05);

  // Hysteresis test: error drops to +70ms (below 100ms, but above hysteresis 50ms)
  controller.updateVideoPts(1070);
  EXPECT_DOUBLE_EQ(controller.getAudioSpeedRatio(), 1.05);

  // Error drops to +40ms (below hysteresis 50ms) -> returns to 1.0
  controller.updateVideoPts(1040);
  EXPECT_DOUBLE_EQ(controller.getAudioSpeedRatio(), 1.0);
}

TEST(AVSyncControllerTest, NegativeDriftSlowsDownAudio) {
  AVSyncController controller(100, 50, 200, 1000);

  controller.updateAudioPts(1000);
  controller.updateVideoPts(850);  // -150ms drift (audio ahead of video)

  EXPECT_EQ(controller.calculateSyncErrorMs(), -150);
  EXPECT_FALSE(controller.isSynchronized());
  EXPECT_DOUBLE_EQ(controller.getAudioSpeedRatio(), 0.95);

  // Within hysteresis: returns to 1.0
  controller.updateVideoPts(980);  // -20ms drift
  EXPECT_DOUBLE_EQ(controller.getAudioSpeedRatio(), 1.0);
}

TEST(AVSyncControllerTest, DropVideoFrameWhenExcessivelyLate) {
  AVSyncController controller(100, 50, 200, 1000);

  controller.updateAudioPts(1000);

  // Frame is late by 250ms (pts=750 vs audio 1000)
  EXPECT_TRUE(controller.shouldDropVideoFrame(750));

  // Frame is late by 150ms (below 200ms threshold)
  EXPECT_FALSE(controller.shouldDropVideoFrame(850));
}

TEST(AVSyncControllerTest, ExtremeDiscontinuityTriggersResetHandling) {
  AVSyncController controller(100, 50, 200, 1000);

  controller.updateAudioPts(1000);
  controller.updateVideoPts(5000);  // +4000ms jump (stream discontinuity / seek)

  // Controller should not drop frame or panic audio ratio
  EXPECT_DOUBLE_EQ(controller.getAudioSpeedRatio(), 1.0);
  // Frame PTS with huge negative drift relative to audio clock (e.g. -1500ms < -1000ms threshold)
  EXPECT_FALSE(controller.shouldDropVideoFrame(-500));
}

TEST(AVSyncControllerTest, ResetClearsClocks) {
  AVSyncController controller;
  controller.updateAudioPts(1000);
  controller.updateVideoPts(1200);

  EXPECT_FALSE(controller.isSynchronized());

  controller.reset();
  EXPECT_TRUE(controller.isSynchronized());
  EXPECT_EQ(controller.calculateSyncErrorMs(), 0);
  EXPECT_DOUBLE_EQ(controller.getAudioSpeedRatio(), 1.0);
}

TEST(AVSyncControllerTest, ConcurrentClockUpdates) {
  AVSyncController controller;
  std::atomic<bool> running{true};

  std::thread audio_thread([&]() {
    for (int64_t pts = 0; pts < 1000 && running.load(); pts += 20) {
      controller.updateAudioPts(pts);
      std::this_thread::yield();
    }
  });

  std::thread video_thread([&]() {
    for (int64_t pts = 0; pts < 1000 && running.load(); pts += 33) {
      controller.updateVideoPts(pts);
      controller.getAudioSpeedRatio();
      controller.calculateSyncErrorMs();
      std::this_thread::yield();
    }
  });

  audio_thread.join();
  running = false;
  video_thread.join();

  EXPECT_NO_THROW(controller.calculateSyncErrorMs());
}
