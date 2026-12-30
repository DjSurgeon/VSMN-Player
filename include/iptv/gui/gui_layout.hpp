#pragma once

namespace iptv::gui {

/** @brief Axis-aligned 2D rectangle in screen pixel coordinates. */
struct LayoutRect {
  float x{0.0f};       ///< Left edge in pixels.
  float y{0.0f};       ///< Top edge in pixels.
  float width{0.0f};   ///< Rectangle width in pixels.
  float height{0.0f};  ///< Rectangle height in pixels.
};

/** @brief Configurable panel proportions for the main application window. */
struct LayoutConfig {
  float side_panel_width{300.0f};  ///< Desired right side panel width in pixels.
  float bottom_bar_height{72.0f};  ///< Desired bottom control bar height in pixels.
  bool side_panel_open{true};      ///< Whether the right side panel is currently expanded.
};

/** @brief Non-overlapping regions of the main player window. */
struct MainLayout {
  LayoutRect video;       ///< Top-left transparent video viewport region.
  LayoutRect side_panel;  ///< Collapsible right channel list & URL input panel.
  LayoutRect bottom_bar;  ///< Full-width bottom playback controls & telemetry bar.
};

/**
 * @brief Computes non-overlapping main window layout regions for any viewport size.
 * @param window_width Total window width in pixels.
 * @param window_height Total window height in pixels.
 * @param config Optional panel sizing and collapse configuration.
 * @return Computed MainLayout with clamped, non-overlapping bounds.
 */
[[nodiscard]] MainLayout computeMainLayout(float window_width, float window_height,
                                           const LayoutConfig& config = {}) noexcept;

/**
 * @brief Clamps a desired side panel width to [200px, min(500px, 60% of window_width)].
 * @param desired_width Requested panel width in pixels (NaN/inf fallback to 300px).
 * @param window_width Current total window width in pixels.
 * @return Clamped side panel width in pixels.
 */
[[nodiscard]] float clampSidePanelWidth(float desired_width, float window_width) noexcept;
}  // namespace iptv::gui
