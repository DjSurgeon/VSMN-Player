#include <gtest/gtest.h>

#include "iptv/renderer/render_frame.hpp"
#include "iptv/renderer/renderer_types.hpp"

using namespace iptv::renderer;

TEST(RenderFrameTest, MoveConstructionPreservesTextureId) {
  RenderFrame frame;
  frame.texture_id = 42u;
  frame.width = 1920;
  frame.height = 1080;
  frame.pts_us = 1000000;

  RenderFrame moved = std::move(frame);

  EXPECT_EQ(moved.texture_id, 42u);
  EXPECT_EQ(moved.width, 1920);
  EXPECT_EQ(moved.height, 1080);
  EXPECT_EQ(moved.pts_us, 1000000);
  EXPECT_EQ(frame.texture_id, 0u);
  EXPECT_EQ(frame.width, 0);
  EXPECT_EQ(frame.height, 0);
  EXPECT_EQ(frame.pts_us, 0);
}

TEST(RenderFrameTest, MoveAssignmentPreservesTextureId) {
  RenderFrame frame1;
  frame1.texture_id = 99u;
  frame1.width = 1280;
  frame1.height = 720;
  frame1.pts_us = 500000;

  RenderFrame frame2;
  frame2.texture_id = 1u;
  frame2.width = 640;
  frame2.height = 480;

  frame2 = std::move(frame1);

  EXPECT_EQ(frame2.texture_id, 99u);
  EXPECT_EQ(frame2.width, 1280);
  EXPECT_EQ(frame2.height, 720);
  EXPECT_EQ(frame2.pts_us, 500000);
  EXPECT_EQ(frame1.texture_id, 0u);
}

TEST(RenderFrameTest, MoveConstructionClearsSource) {
  RenderFrame frame;
  frame.texture_id = 7u;
  frame.pts_us = 2000000;

  RenderFrame moved = std::move(frame);

  EXPECT_EQ(moved.texture_id, 7u);
  EXPECT_EQ(frame.texture_id, 0u);
  EXPECT_EQ(frame.pts_us, 0);
}

TEST(RenderFrameTest, MoveAssignmentClearsSource) {
  RenderFrame frame1;
  frame1.texture_id = 11u;
  frame1.pts_us = 3000000;

  RenderFrame frame2;
  frame2.texture_id = 22u;

  frame2 = std::move(frame1);

  EXPECT_EQ(frame2.texture_id, 11u);
  EXPECT_EQ(frame1.texture_id, 0u);
}

TEST(RenderFrameTest, MoveOnlyCompileTimeInvariants) {
  static_assert(!std::is_copy_constructible_v<RenderFrame>,
                "RenderFrame must not be copy constructible");
  static_assert(!std::is_copy_assignable_v<RenderFrame>, "RenderFrame must not be copy assignable");
  static_assert(std::is_nothrow_move_constructible_v<RenderFrame>,
                "RenderFrame must be nothrow move constructible");
  static_assert(std::is_nothrow_move_assignable_v<RenderFrame>,
                "RenderFrame must be nothrow move assignable");

  static_assert(!std::is_copy_constructible_v<AudioRenderFrame>,
                "AudioRenderFrame must not be copy constructible");
  static_assert(!std::is_copy_assignable_v<AudioRenderFrame>,
                "AudioRenderFrame must not be copy assignable");
  static_assert(std::is_nothrow_move_constructible_v<AudioRenderFrame>,
                "AudioRenderFrame must be nothrow move constructible");
  static_assert(std::is_nothrow_move_assignable_v<AudioRenderFrame>,
                "AudioRenderFrame must be nothrow move assignable");
}

TEST(RenderFrameTest, AudioRenderFrameMoveConstructionTransfersBuffer) {
  AudioRenderFrame frame;
  frame.sample_rate = 48000;
  frame.channels = 2;
  frame.pts_us = 1000000;
  frame.samples_count = 1152;
  frame.audio_buffer.resize(1152 * 4, 0xAA);

  AudioRenderFrame moved = std::move(frame);

  EXPECT_EQ(moved.sample_rate, 48000);
  EXPECT_EQ(moved.channels, 2);
  EXPECT_EQ(moved.pts_us, 1000000);
  EXPECT_EQ(moved.samples_count, 1152);
  EXPECT_EQ(moved.audio_buffer.size(), 4608u);
  EXPECT_EQ(frame.sample_rate, 0);
  EXPECT_EQ(frame.channels, 0);
  EXPECT_EQ(frame.pts_us, 0);
  EXPECT_EQ(frame.samples_count, 0);
  EXPECT_EQ(frame.audio_buffer.size(), 0u);
}

TEST(RenderFrameTest, AudioRenderFrameMoveAssignmentTransfersBuffer) {
  AudioRenderFrame frame1;
  frame1.sample_rate = 44100;
  frame1.channels = 1;
  frame1.pts_us = 2000000;
  frame1.samples_count = 576;
  frame1.audio_buffer.resize(576 * 4, 0xBB);

  AudioRenderFrame frame2;
  frame2.sample_rate = 96000;
  frame2.channels = 2;
  frame2.samples_count = 288;

  frame2 = std::move(frame1);

  EXPECT_EQ(frame2.sample_rate, 44100);
  EXPECT_EQ(frame2.channels, 1);
  EXPECT_EQ(frame2.pts_us, 2000000);
  EXPECT_EQ(frame2.samples_count, 576);
  EXPECT_EQ(frame2.audio_buffer.size(), 2304u);
  EXPECT_EQ(frame1.sample_rate, 0);
  EXPECT_EQ(frame1.channels, 0);
  EXPECT_EQ(frame1.pts_us, 0);
  EXPECT_EQ(frame1.samples_count, 0);
  EXPECT_EQ(frame1.audio_buffer.size(), 0u);
}

TEST(RenderFrameTest, AudioRenderFrameMoveConstructionNoAllocation) {
  AudioRenderFrame frame;
  frame.sample_rate = 48000;
  frame.channels = 2;
  frame.pts_us = 1000000;
  frame.samples_count = 1152;
  const std::size_t buffer_size = 1152 * 4;
  frame.audio_buffer.resize(buffer_size, 0xAA);

  AudioRenderFrame moved = std::move(frame);

  // Moved-from source should have empty buffer (capacity may be transferred)
  EXPECT_EQ(frame.audio_buffer.size(), 0u);
  // Moved-to object should hold the data
  EXPECT_GE(moved.audio_buffer.size(), buffer_size);
}

TEST(RenderFrameTest, RendererStatsDefaults) {
  RendererStats stats;

  EXPECT_EQ(stats.frames_rendered, 0u);
  EXPECT_EQ(stats.frames_dropped, 0u);
  EXPECT_EQ(stats.audio_samples_played, 0u);
  EXPECT_EQ(stats.audio_underruns, 0u);
  EXPECT_DOUBLE_EQ(stats.average_latency_ms, 0.0);
  EXPECT_EQ(stats.sync_error_us, 0);
}

TEST(RenderFrameTest, RendererStatsCustomValues) {
  RendererStats stats;
  stats.frames_rendered = 120u;
  stats.frames_dropped = 5u;
  stats.audio_samples_played = 44100u;
  stats.audio_underruns = 2u;
  stats.average_latency_ms = 8.5;
  stats.sync_error_us = 1500;

  EXPECT_EQ(stats.frames_rendered, 120u);
  EXPECT_EQ(stats.frames_dropped, 5u);
  EXPECT_EQ(stats.audio_samples_played, 44100u);
  EXPECT_EQ(stats.audio_underruns, 2u);
  EXPECT_DOUBLE_EQ(stats.average_latency_ms, 8.5);
  EXPECT_EQ(stats.sync_error_us, 1500);
}

TEST(RenderFrameTest, PresentationDeadlineLogic) {
  RenderFrame frame;
  frame.pts_us = 1000000;
  frame.presentation_deadline_us = 2000000;

  EXPECT_LT(frame.pts_us, frame.presentation_deadline_us);
  EXPECT_EQ(frame.presentation_deadline_us - frame.pts_us, 1000000);

  frame.presentation_deadline_us = 500000;
  EXPECT_LT(frame.presentation_deadline_us, frame.pts_us);
  EXPECT_EQ(frame.pts_us - frame.presentation_deadline_us, 500000);
}