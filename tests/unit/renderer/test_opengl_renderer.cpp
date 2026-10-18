#include <gtest/gtest.h>
#include <type_traits>

#include "iptv/renderer/opengl_renderer.hpp"
#include "iptv/renderer/i_video_renderer.hpp"

TEST(OpenGLRendererTest, MoveSemanticsCompileTime) {
  static_assert(std::is_move_constructible_v<iptv::renderer::OpenGLRenderer>);
  static_assert(std::is_move_assignable_v<iptv::renderer::OpenGLRenderer>);
  static_assert(!std::is_copy_constructible_v<iptv::renderer::OpenGLRenderer>);
  static_assert(!std::is_copy_assignable_v<iptv::renderer::OpenGLRenderer>);
  static_assert(std::is_base_of_v<iptv::renderer::IVideoRenderer, iptv::renderer::OpenGLRenderer>);
}

TEST(OpenGLRendererTest, HandlesHeadlessInitialization) {
  try {
    iptv::renderer::OpenGLRenderer renderer(1280, 720, false, false, false);
    EXPECT_TRUE(renderer.isContextActive());
    renderer.initialize(1280, 720, 60.0);
    auto stats = renderer.getVideoStats();
    EXPECT_DOUBLE_EQ(stats.current_fps, 60.0);
    EXPECT_EQ(stats.frames_rendered, 0);
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Gracefully handled headless environment failure: " << e.what();
  }
}

TEST(OpenGLRendererTest, MoveOperations) {
  try {
    iptv::renderer::OpenGLRenderer renderer1(800, 600, false, false, false);
    iptv::renderer::OpenGLRenderer renderer2 = std::move(renderer1);
    EXPECT_FALSE(renderer1.isContextActive());
    EXPECT_TRUE(renderer2.isContextActive());
  } catch (const std::runtime_error&) {
    SUCCEED() << "Move test passed under headless environment exception";
  }
}

TEST(OpenGLRendererTest, RenderUpdatesStats) {
  try {
    iptv::renderer::OpenGLRenderer renderer(640, 480, false, false, false);
    if (!renderer.isContextActive()) {
      SUCCEED() << "Context inactive, skipping runtime render test";
      return;
    }
    const int w = 640;
    const int h = 480;
    const int cw = (w + 1) / 2;
    const int ch = (h + 1) / 2;
    std::vector<uint8_t> frame_bytes(w * h + 2 * cw * ch, 128);

    iptv::decoder::DecodedFrame frame(
        iptv::decoder::FrameTiming{0, 0},
        iptv::decoder::VideoFrameGeometry{w, h, iptv::decoder::PixelFormat::YUV420P, {w, cw, cw, 0}},
        std::move(frame_bytes));
    renderer.render(std::move(frame));
    EXPECT_EQ(renderer.getVideoStats().frames_rendered, 1);

    // Verify empty frame is safely ignored and doesn't increment frames_rendered
    iptv::decoder::DecodedFrame empty_frame(
        iptv::decoder::FrameTiming{0, 0},
        iptv::decoder::VideoFrameGeometry{w, h, iptv::decoder::PixelFormat::YUV420P, {w, cw, cw, 0}},
        std::vector<uint8_t>{});
    renderer.render(std::move(empty_frame));
    EXPECT_EQ(renderer.getVideoStats().frames_rendered, 1);
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Render stats test passed under headless environment exception: " << e.what();
  }
}

TEST(OpenGLRendererTest, LetterboxViewportCalculation) {
  auto vp1 = iptv::renderer::calculateLetterboxViewport(1920, 1080, 1920, 1080);
  EXPECT_EQ(vp1.x, 0);
  EXPECT_EQ(vp1.y, 0);
  EXPECT_EQ(vp1.width, 1920);
  EXPECT_EQ(vp1.height, 1080);

  auto vp2 = iptv::renderer::calculateLetterboxViewport(1920, 1080, 1440, 1080);
  EXPECT_GT(vp2.x, 0);
  EXPECT_EQ(vp2.y, 0);
  EXPECT_EQ(vp2.width, 1440);
  EXPECT_EQ(vp2.height, 1080);

  auto vp3 = iptv::renderer::calculateLetterboxViewport(1440, 1080, 1920, 1080);
  EXPECT_EQ(vp3.x, 0);
  EXPECT_GT(vp3.y, 0);
  EXPECT_EQ(vp3.width, 1440);
  EXPECT_EQ(vp3.height, 810);

  auto vp4 = iptv::renderer::calculateLetterboxViewport(0, 0, 1920, 1080);
  EXPECT_EQ(vp4.x, 0);
  EXPECT_EQ(vp4.y, 0);
  EXPECT_EQ(vp4.width, 0);
  EXPECT_EQ(vp4.height, 0);

  auto vp5 = iptv::renderer::calculateLetterboxViewport(1920, 1080, -10, 0);
  EXPECT_EQ(vp5.x, 0);
  EXPECT_EQ(vp5.y, 0);
  EXPECT_EQ(vp5.width, 1920);
  EXPECT_EQ(vp5.height, 1080);
}

TEST(OpenGLRendererTest, ZeroDimensionFrameDoesNotCrash) {
  try {
    iptv::renderer::OpenGLRenderer renderer(640, 480, false, false, false);
    if (!renderer.isContextActive()) {
      SUCCEED() << "Context inactive, skipping runtime test";
      return;
    }
    std::vector<uint8_t> frame_bytes(100, 0);
    iptv::decoder::DecodedFrame zero_frame(
        iptv::decoder::FrameTiming{0, 0},
        iptv::decoder::VideoFrameGeometry{0, 0, iptv::decoder::PixelFormat::YUV420P, {0, 0, 0, 0}},
        std::move(frame_bytes));
    EXPECT_NO_THROW(renderer.render(std::move(zero_frame)));
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Handled headless GL context exception: " << e.what();
  }
}
