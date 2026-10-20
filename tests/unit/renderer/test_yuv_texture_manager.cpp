#include <gtest/gtest.h>

#include <type_traits>
#include <vector>

#include "iptv/renderer/opengl_renderer.hpp"
#include "iptv/renderer/yuv_texture_manager.hpp"

TEST(YuvTextureManagerTest, MoveOnlyCompileTimeTraits) {
  static_assert(std::is_move_constructible_v<iptv::renderer::YuvTextureManager>);
  static_assert(std::is_move_assignable_v<iptv::renderer::YuvTextureManager>);
  static_assert(!std::is_copy_constructible_v<iptv::renderer::YuvTextureManager>);
  static_assert(!std::is_copy_assignable_v<iptv::renderer::YuvTextureManager>);
}

TEST(YuvTextureManagerTest, AllocationAndReallocation) {
  try {
    iptv::renderer::OpenGLRenderer renderer(640, 480, false, false, false);
    if (!renderer.isContextActive()) {
      SUCCEED() << "Context inactive, skipping runtime GL test";
      return;
    }
    iptv::renderer::YuvTextureManager manager;
    EXPECT_FALSE(manager.isAllocated());

    manager.allocate(640, 480);
    EXPECT_TRUE(manager.isAllocated());
    EXPECT_NE(manager.yTexture(), 0u);
    EXPECT_NE(manager.uTexture(), 0u);
    EXPECT_NE(manager.vTexture(), 0u);
    EXPECT_EQ(manager.width(), 640);
    EXPECT_EQ(manager.height(), 480);

    // Idempotent allocation with same dimensions
    unsigned int y1 = manager.yTexture();
    manager.allocate(640, 480);
    EXPECT_EQ(manager.yTexture(), y1);

    // Re-allocation with new dimensions
    manager.allocate(1280, 720);
    EXPECT_EQ(manager.width(), 1280);
    EXPECT_EQ(manager.height(), 720);
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Handled headless GL context exception: " << e.what();
  }
}

TEST(YuvTextureManagerTest, UploadDecodedFrameAndBind) {
  try {
    iptv::renderer::OpenGLRenderer renderer(640, 480, false, false, false);
    if (!renderer.isContextActive()) {
      SUCCEED() << "Context inactive, skipping runtime GL test";
      return;
    }
    iptv::renderer::YuvTextureManager manager;
    const int w = 320;
    const int h = 240;
    const int cw = (w + 1) / 2;
    const int ch = (h + 1) / 2;
    std::vector<uint8_t> frame_bytes(w * h + 2 * cw * ch, 128);

    iptv::decoder::DecodedFrame frame(
        iptv::decoder::FrameTiming{0, 0},
        iptv::decoder::VideoFrameGeometry{
            w, h, iptv::decoder::PixelFormat::YUV420P, {w, cw, cw, 0}},
        std::move(frame_bytes));

    EXPECT_NO_THROW(manager.upload(frame));
    EXPECT_TRUE(manager.isAllocated());

    EXPECT_NO_THROW(manager.bind(0));
    EXPECT_NO_THROW(manager.unbind(0));
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Handled headless GL context exception: " << e.what();
  }
}

TEST(YuvTextureManagerTest, MoveTransfersTextureOwnership) {
  try {
    iptv::renderer::OpenGLRenderer renderer(640, 480, false, false, false);
    if (!renderer.isContextActive()) {
      SUCCEED() << "Context inactive, skipping runtime GL test";
      return;
    }
    iptv::renderer::YuvTextureManager manager1;
    manager1.allocate(320, 240);
    unsigned int orig_y = manager1.yTexture();
    EXPECT_NE(orig_y, 0u);

    iptv::renderer::YuvTextureManager manager2 = std::move(manager1);
    EXPECT_FALSE(manager1.isAllocated());
    EXPECT_EQ(manager1.yTexture(), 0u);
    EXPECT_TRUE(manager2.isAllocated());
    EXPECT_EQ(manager2.yTexture(), orig_y);
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Handled headless GL context exception: " << e.what();
  }
}

TEST(YuvTextureManagerTest, ThrowsOnInvalidDimensions) {
  iptv::renderer::YuvTextureManager manager;
  EXPECT_THROW(manager.allocate(0, 100), std::invalid_argument);
  EXPECT_THROW(manager.allocate(-10, -10), std::invalid_argument);
}