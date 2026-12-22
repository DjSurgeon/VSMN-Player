#include <gtest/gtest.h>

#include <stdexcept>
#include <type_traits>
#include <utility>

#include "iptv/gui/imgui_overlay.hpp"

namespace iptv::gui::test {

TEST(ImGuiOverlayTest, MoveOnlyCompileTimeTraits) {
  EXPECT_FALSE(std::is_copy_constructible_v<ImGuiOverlay>);
  EXPECT_FALSE(std::is_copy_assignable_v<ImGuiOverlay>);
  EXPECT_TRUE(std::is_move_constructible_v<ImGuiOverlay>);
  EXPECT_TRUE(std::is_move_assignable_v<ImGuiOverlay>);
}

TEST(ImGuiOverlayTest, DefaultConstructedIsUninitializedAndSafeToDestroy) {
  ImGuiOverlay overlay;
  EXPECT_FALSE(overlay.isInitialized());
}

TEST(ImGuiOverlayTest, InitializeWithNullWindowThrowsInvalidArgument) {
  ImGuiOverlay overlay;
  EXPECT_THROW(overlay.initialize(nullptr), std::invalid_argument);
  EXPECT_FALSE(overlay.isInitialized());
}

TEST(ImGuiOverlayTest, ShutdownIsIdempotentWhenUninitialized) {
  ImGuiOverlay overlay;
  EXPECT_NO_THROW(overlay.shutdown());
  EXPECT_NO_THROW(overlay.shutdown());
  EXPECT_FALSE(overlay.isInitialized());
}

TEST(ImGuiOverlayTest, MoveSemanticsTransferOwnershipSafely) {
  ImGuiOverlay first;
  ImGuiOverlay second(std::move(first));
  EXPECT_FALSE(second.isInitialized());

  ImGuiOverlay third;
  third = std::move(second);
  EXPECT_NO_THROW(third.shutdown());
  EXPECT_NO_THROW(first.shutdown());
}

}  // namespace iptv::gui::test
