#include "iptv/gui/gui_layout.hpp"

#include <algorithm>
#include <cmath>

namespace iptv::gui {

MainLayout computeMainLayout(float window_width, float window_height,
                             const LayoutConfig& config) noexcept {
  MainLayout layout{};
  if (window_width <= 0.0f || window_height <= 0.0f) {
    return layout;
  }

  const float max_side = window_width * 0.40f;
  const float max_bottom = window_height * 0.30f;

  const float side_w =
      config.side_panel_open ? std::clamp(config.side_panel_width, 0.0f, max_side) : 0.0f;
  const float bottom_h = std::clamp(config.bottom_bar_height, 0.0f, max_bottom);

  const float video_w = window_width - side_w;
  const float video_h = window_height - bottom_h;

  layout.video = LayoutRect{0.0f, 0.0f, video_w, video_h};
  layout.side_panel = LayoutRect{video_w, 0.0f, side_w, video_h};
  layout.bottom_bar = LayoutRect{0.0f, video_h, window_width, bottom_h};
  return layout;
}

float clampSidePanelWidth(float desired_width, float window_width) noexcept {
  constexpr float kMinWidth = 200.0f;
  constexpr float kMaxWidth = 500.0f;
  constexpr float kDefaultWidth = 300.0f;
  const float base = std::isfinite(desired_width) ? desired_width : kDefaultWidth;
  const float max_for_window = (std::isfinite(window_width) && window_width > 0.0f)
                                   ? std::min(kMaxWidth, std::max(kMinWidth, window_width * 0.6f))
                                   : kMaxWidth;
  return std::clamp(base, kMinWidth, max_for_window);
}
}  // namespace iptv::gui
