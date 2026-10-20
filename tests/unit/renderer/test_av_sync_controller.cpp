#include <gtest/gtest.h>

#include <atomic>
#include <thread>
#include <vector>

#include "iptv/renderer/av_sync_controller.hpp"

using namespace iptv::renderer;

TEST(AVSyncControllerTest, Case1_PerfectSync) {
  AVSyncController controller;
  controller.updateAudioPts(1000);
  controller.updateVideoPts(1000);

  EXPECT_TRUE(controller.isSynchronized());
  EXPECT_EQ(controller.calculateSyncErrorMs(), 0);
  EXPECT_DOUBLE_EQ(controller.getAudioSpeedRatio(), 1.0);
}

TEST(AVSyncControllerTest, Case2_VideoAheadSmall) {
  AVSyncController controller(100, 50, 200, 1000);

  controller.updateAudioPts(1000);
  controller.updateVideoPts(1050);  // +50ms (within ±100ms tolerance)

  EXPECT_EQ(controller.calculateSyncErrorMs(), 50);
  EXPECT_TRUE(controller.isSynchronized());
  EXPECT_DOUBLE_EQ(controller.getAudioSpeedRatio(), 1.0);
  EXPECT_FALSE(controller.shouldDropVideoFrame(1050));
}

TEST(AVSyncControllerTest, Case3_VideoAheadLarge) {
  AVSyncController controller(100, 50, 200, 1000);

  controller.updateAudioPts(1000);
  controller.updateVideoPts(1150);  // +150ms drift

  EXPECT_EQ(controller.calculateSyncErrorMs(), 150);
  EXPECT_FALSE(controller.isSynchronized());
  EXPECT_DOUBLE_EQ(controller.getAudioSpeedRatio(), 1.05);
}

TEST(AVSyncControllerTest, Case4_AudioAheadSmall) {
  AVSyncController controller(100, 50, 200, 1000);

  controller.updateAudioPts(1000);
  controller.updateVideoPts(950);  // -50ms drift

  EXPECT_EQ(controller.calculateSyncErrorMs(), -50);
  EXPECT_TRUE(controller.isSynchronized());
  EXPECT_DOUBLE_EQ(controller.getAudioSpeedRatio(), 1.0);
}

TEST(AVSyncControllerTest, Case5_AudioAheadLarge) {
  AVSyncController controller(100, 50, 200, 1000);

  controller.updateAudioPts(1000);
  controller.updateVideoPts(800);  // -200ms drift

  EXPECT_EQ(controller.calculateSyncErrorMs(), -200);
  EXPECT_FALSE(controller.isSynchronized());
  EXPECT_DOUBLE_EQ(controller.getAudioSpeedRatio(), 0.95);
  // Video frame from the past (pts=750 vs audio 1000) should be dropped
  EXPECT_TRUE(controller.shouldDropVideoFrame(750));
}

TEST(AVSyncControllerTest, Case6_SyncRecoveryAndConvergence) {
  AVSyncController controller(100, 50, 200, 1000);

  int64_t video_clock = 1300;
  int64_t audio_clock = 1000;  // Initial error: +300ms (video ahead)

  controller.updateAudioPts(audio_clock);
  controller.updateVideoPts(video_clock);

  // High drift triggers speedup
  double speed_ratio = controller.getAudioSpeedRatio();
  EXPECT_DOUBLE_EQ(speed_ratio, 1.05);

  // Simulate discrete time steps: each step video advances 20ms, audio advances 20ms * speed_ratio
  int steps = 0;
  while (controller.calculateSyncErrorMs() > 50 && steps < 500) {
    video_clock += 20;
    // Audio plays faster at 1.05x -> advances 21ms per 20ms video step (net convergence: 1ms per
    // step)
    audio_clock += static_cast<int64_t>(20.0 * speed_ratio);
    controller.updateVideoPts(video_clock);
    controller.updateAudioPts(audio_clock);
    speed_ratio = controller.getAudioSpeedRatio();
    steps++;
  }

  // Converged inside hysteresis window (<= 50ms)
  EXPECT_LE(controller.calculateSyncErrorMs(), 50);
  EXPECT_TRUE(controller.isSynchronized());
  EXPECT_DOUBLE_EQ(controller.getAudioSpeedRatio(), 1.0);
}

TEST(AVSyncControllerTest, ExtremeDiscontinuityTriggersResetHandling) {
  AVSyncController controller(100, 50, 200, 1000);

  controller.updateAudioPts(1000);
  controller.updateVideoPts(5000);  // +4000ms jump (stream discontinuity / seek)

  // Controller should not drop frame or panic audio ratio
  EXPECT_DOUBLE_EQ(controller.getAudioSpeedRatio(), 1.0);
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
