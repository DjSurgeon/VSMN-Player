#include <gtest/gtest.h>

#include <atomic>
#include <chrono>

#include "iptv/renderer/clock_pacer.hpp"

using namespace iptv::renderer;

TEST(ClockPacerTest, InitialStateNotStarted) {
  ClockPacer pacer;
  EXPECT_FALSE(pacer.isStarted());
  EXPECT_EQ(pacer.basePts(), 0);
}

TEST(ClockPacerTest, FirstFrameInitializesClockWithZeroWait) {
  ClockPacer pacer;
  auto now = std::chrono::steady_clock::time_point(std::chrono::milliseconds(0));
  auto decision = pacer.evaluate(0, now);
  EXPECT_TRUE(pacer.isStarted());
  EXPECT_EQ(pacer.basePts(), 0);
  EXPECT_EQ(decision.wait_ms, 0);
  EXPECT_FALSE(decision.discontinuity);
}

TEST(ClockPacerTest, CalculatesCorrectDelayFor25FpsStream) {
  ClockPacer pacer;
  auto now = std::chrono::steady_clock::time_point(std::chrono::milliseconds(0));
  pacer.evaluate(0, now);
  auto decision = pacer.evaluate(40, now);
  EXPECT_FALSE(decision.discontinuity);
  EXPECT_EQ(decision.wait_ms, 40);
}

TEST(ClockPacerTest, ClampsMaximumDelayToConfiguredThreshold) {
  ClockPacer pacer(200);
  auto now = std::chrono::steady_clock::time_point(std::chrono::milliseconds(0));
  pacer.evaluate(0, now);
  auto decision = pacer.evaluate(500, now);
  EXPECT_FALSE(decision.discontinuity);
  EXPECT_EQ(decision.wait_ms, 200);
}

TEST(ClockPacerTest, DetectsAndResetsOnForwardDiscontinuity) {
  ClockPacer pacer;
  auto now = std::chrono::steady_clock::time_point(std::chrono::milliseconds(0));
  pacer.evaluate(0, now);
  auto decision = pacer.evaluate(600, now);
  EXPECT_TRUE(decision.discontinuity);
  EXPECT_FALSE(pacer.isStarted());
}

TEST(ClockPacerTest, DetectsAndResetsOnBackwardDiscontinuity) {
  ClockPacer pacer;
  auto now = std::chrono::steady_clock::time_point(std::chrono::milliseconds(0));
  pacer.evaluate(0, now);
  auto decision = pacer.evaluate(-600, now);
  EXPECT_TRUE(decision.discontinuity);
  EXPECT_FALSE(pacer.isStarted());
}

TEST(ClockPacerTest, WaitReturnsFalseImmediatelyWhenStopFlagTriggered) {
  std::atomic<bool> stop_flag{false};
  ClockPacer pacer;
  stop_flag.store(true, std::memory_order_release);
  EXPECT_FALSE(pacer.wait(100, stop_flag));
}

TEST(ClockPacerTest, ResetRestoresUnstartedState) {
  ClockPacer pacer;
  auto now = std::chrono::steady_clock::time_point(std::chrono::milliseconds(0));
  pacer.evaluate(0, now);
  EXPECT_TRUE(pacer.isStarted());
  pacer.reset();
  EXPECT_FALSE(pacer.isStarted());
  EXPECT_EQ(pacer.basePts(), 0);
}


TEST(ClockPacerTest, WaitZeroReturnsTrueImmediately) {
  std::atomic<bool> stop_flag{false};
  ClockPacer pacer;
  EXPECT_TRUE(pacer.wait(0, stop_flag));
  EXPECT_TRUE(pacer.wait(-10, stop_flag));
}

TEST(ClockPacerTest, WaitAccurateDuration) {
  std::atomic<bool> stop_flag{false};
  ClockPacer pacer;
  auto start = std::chrono::steady_clock::now();
  bool ok = pacer.wait(20, stop_flag);
  auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - start)
                        .count();
  EXPECT_TRUE(ok);
  EXPECT_GE(elapsed_ms, 19);
  EXPECT_LE(elapsed_ms, 35);
}


TEST(ClockPacerTest, EvaluateAudioMasterWithinDeadbandReturnsZeroWait) {
  ClockPacer pacer(100, 1000);
  EXPECT_EQ(pacer.evaluateAudioMaster(1000, 1000).wait_ms, 0);
  EXPECT_EQ(pacer.evaluateAudioMaster(1015, 1000).wait_ms, 0);
  EXPECT_EQ(pacer.evaluateAudioMaster(985, 1000).wait_ms, 0);
}

TEST(ClockPacerTest, EvaluateAudioMasterVideoAheadReturnsWaitClamped) {
  ClockPacer pacer(100, 1000);
  auto d1 = pacer.evaluateAudioMaster(1050, 1000);
  EXPECT_FALSE(d1.discontinuity);
  EXPECT_EQ(d1.wait_ms, 50);

  auto d2 = pacer.evaluateAudioMaster(1300, 1000);
  EXPECT_FALSE(d2.discontinuity);
  EXPECT_EQ(d2.wait_ms, 100);  // Clamped to max_wait_ms
}

TEST(ClockPacerTest, EvaluateAudioMasterVideoBehindReturnsZeroWait) {
  ClockPacer pacer(100, 1000);
  auto d = pacer.evaluateAudioMaster(950, 1000);
  EXPECT_FALSE(d.discontinuity);
  EXPECT_EQ(d.wait_ms, 0);
}

TEST(ClockPacerTest, EvaluateAudioMasterDiscontinuityDetected) {
  ClockPacer pacer(100, 500);
  auto d = pacer.evaluateAudioMaster(2000, 1000);
  EXPECT_TRUE(d.discontinuity);
  EXPECT_EQ(d.wait_ms, 0);
}
