#pragma once

#include <string>
#include <string_view>

#include "iptv/gui/gui_layout.hpp"

namespace iptv::gui {

enum class UiTheme { Dark, Light };

[[nodiscard]] std::string_view themeToString(UiTheme theme) noexcept;
[[nodiscard]] UiTheme themeFromString(std::string_view str) noexcept;
[[nodiscard]] UiTheme toggleTheme(UiTheme theme) noexcept;

struct OsdOverlayState {
  std::string text;
  float remaining_sec{0.0f};
  float total_sec{1.5f};
};

void triggerOsd(OsdOverlayState& state, std::string text, float duration_sec = 1.5f);
void tickOsd(OsdOverlayState& state, float delta_sec) noexcept;
[[nodiscard]] float osdAlpha(const OsdOverlayState& state) noexcept;
void applyImGuiTheme(UiTheme theme);
void renderOsdOverlay(const OsdOverlayState& state, const LayoutRect& viewport);

}  // namespace iptv::gui
