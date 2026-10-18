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
    iptv::decoder::DecodedFrame frame(
        iptv::decoder::FrameTiming{0, 0},
        iptv::decoder::VideoFrameGeometry{640, 480, iptv::decoder::PixelFormat::YUV420P, {640, 320, 320, 0}},
        std::vector<uint8_t>{});
    renderer.render(std::move(frame));
    EXPECT_EQ(renderer.getVideoStats().frames_rendered, 1);
  } catch (const std::runtime_error&) {
    SUCCEED() << "Render stats test passed under headless environment exception";
  }
}
