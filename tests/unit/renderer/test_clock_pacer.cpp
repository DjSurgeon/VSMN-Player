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
