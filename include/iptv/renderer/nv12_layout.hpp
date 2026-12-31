#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace iptv::renderer {

/** @brief Validated plane byte geometry for a semi-planar 8-bit NV12 frame. */
struct Nv12PlaneLayout {
  bool valid{false};
  std::size_t y_size{0};
  std::size_t uv_size{0};
  std::size_t total_size{0};
  int uv_width{0};
  int uv_height{0};
};

/** @brief Zero-copy span views into the Y and interleaved UV planes of an NV12 buffer. */
struct Nv12PlaneViews {
  std::span<const uint8_t> y;
  std::span<const uint8_t> uv;
  bool valid{false};
};

/** @brief Computes and validates NV12 plane sizes, rejecting invalid/odd/oversized dimensions. */
[[nodiscard]] inline Nv12PlaneLayout computeNv12PlaneLayout(int width, int height) noexcept {
  constexpr int kMaxDimension = 16384;
  if (width <= 0 || height <= 0 || (width & 1) != 0 || (height & 1) != 0 || width > kMaxDimension ||
      height > kMaxDimension) {
    return {};
  }
  const auto w = static_cast<std::size_t>(width);
  const auto h = static_cast<std::size_t>(height);
  const std::size_t y_sz = w * h;
  const int uv_w = width / 2;
  const int uv_h = height / 2;
  const std::size_t uv_sz = static_cast<std::size_t>(uv_w) * static_cast<std::size_t>(uv_h) * 2U;
  return Nv12PlaneLayout{true, y_sz, uv_sz, y_sz + uv_sz, uv_w, uv_h};
}

/** @brief Slices a contiguous NV12 byte buffer into zero-copy Y and UV spans. */
[[nodiscard]] inline Nv12PlaneViews splitNv12Buffer(std::span<const uint8_t> buffer, int width,
                                                    int height) noexcept {
  const Nv12PlaneLayout layout = computeNv12PlaneLayout(width, height);
  if (!layout.valid || buffer.size() < layout.total_size) {
    return {};
  }
  return Nv12PlaneViews{buffer.subspan(0, layout.y_size),
                        buffer.subspan(layout.y_size, layout.uv_size), true};
}

}  // namespace iptv::renderer
