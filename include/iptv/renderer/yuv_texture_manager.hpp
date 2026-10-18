#pragma once

#include <cstdint>
#include <span>

#include "iptv/decoder/decoded_frame.hpp"

namespace iptv::renderer {

/**
 * @brief Manages OpenGL texture handles for planar YUV420P frames.
 *
 * Encapsulates allocation, dynamic resizing, plane data upload, and texture unit binding.
 * Move-only RAII lifecycle ensures clean GPU memory management without leaks.
 */
class YuvTextureManager {
 public:
  YuvTextureManager();
  ~YuvTextureManager();

  YuvTextureManager(const YuvTextureManager&) = delete;
  YuvTextureManager& operator=(const YuvTextureManager&) = delete;

  YuvTextureManager(YuvTextureManager&& other) noexcept;
  YuvTextureManager& operator=(YuvTextureManager&& other) noexcept;

  /**
   * @brief Allocates texture storage for the specified dimensions if not already allocated.
   */
  void allocate(int width, int height);

  /**
   * @brief Uploads planar YUV420P data from a DecodedFrame to the GPU textures.
   */
  void upload(const decoder::DecodedFrame& frame);

  /**
   * @brief Uploads raw planar YUV420P spans with explicit dimensions.
   */
  void upload(int width, int height, std::span<const uint8_t> y_plane,
              std::span<const uint8_t> u_plane, std::span<const uint8_t> v_plane);

  /**
   * @brief Binds Y, U, V textures to consecutive texture units starting from base_unit.
   */
  void bind(unsigned int base_unit = 0) const noexcept;

  /**
   * @brief Unbinds textures from their texture units.
   */
  void unbind(unsigned int base_unit = 0) const noexcept;

  unsigned int yTexture() const noexcept { return textures_[0]; }
  unsigned int uTexture() const noexcept { return textures_[1]; }
  unsigned int vTexture() const noexcept { return textures_[2]; }

  int width() const noexcept { return width_; }
  int height() const noexcept { return height_; }
  bool isAllocated() const noexcept { return textures_[0] != 0; }

  /**
   * @brief Explicitly releases OpenGL texture handles while context is current.
   */
  void release() noexcept;

 private:
  unsigned int textures_[3]{0, 0, 0};
  int width_{0};
  int height_{0};
};

}  // namespace iptv::renderer
