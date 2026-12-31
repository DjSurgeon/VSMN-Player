/**
 * @file yuv_texture_manager.hpp
 * @brief Manages OpenGL texture handles for planar YUV420P frames.
 * @details Encapsulates allocation, dynamic resizing, plane data upload, and texture unit binding.
 * Move-only RAII lifecycle ensures clean GPU memory management without leaks.
 */
#pragma once

#include <cstdint>
#include <span>

#include "iptv/decoder/decoded_frame.hpp"

namespace iptv::renderer {

/**
 * @class YuvTextureManager
 * @brief Manages OpenGL texture handles for planar YUV420P frames.
 * @details Encapsulates allocation, dynamic resizing, plane data upload, and texture unit binding.
 * Move-only RAII lifecycle ensures clean GPU memory management without leaks.
 */
class YuvTextureManager {
 public:
  /**
   * @brief Default constructor. Initializes texture handles to zero.
   * @return void
   * @note Constructor is implicitly noexcept.
   */
  YuvTextureManager();
  /**
   * @brief Destructor. Releases OpenGL texture handles.
   * @return void
   * @note Destructor is implicitly noexcept; context need not be current.
   */
  ~YuvTextureManager();

  YuvTextureManager(const YuvTextureManager&) = delete;
  /**
   * @brief Copy assignment operator deleted.
   * @return void
   * @note Self-assignment is not allowed; previous resources are not released.
   */
  YuvTextureManager& operator=(const YuvTextureManager&) = delete;

  /**
   * @brief Move constructor. Transfers ownership of texture handles.
   * @param [in] other Source texture manager to move from.
   * @return void
   * @throws Nothing (noexcept)
   * @note After move, other's texture handles are in valid but unspecified state.
   */
  YuvTextureManager(YuvTextureManager&& other) noexcept;
  /**
   * @brief Move assignment operator. Transfers ownership of texture handles.
   * @param [in] other Source texture manager to move from.
   * @return reference to this
   * @throws Nothing (noexcept)
   * @note Self-assignment is safe; previous resources are released.
   */
  YuvTextureManager& operator=(YuvTextureManager&& other) noexcept;

  /**
   * @brief Allocates texture storage for the specified dimensions if not already allocated.
   * @param [in] width Width of the texture in pixels.
   * @param [in] height Height of the texture in pixels.
   * @return void
   * @throws Nothing (noexcept)
   * @note If textures are already allocated, this call is a no-op unless dimensions change.
   */
  void allocate(int width, int height);

  /**
   * @brief Uploads planar YUV420P data from a DecodedFrame to the GPU textures.
   * @param [in] frame Decoded frame containing planar YUV420P data.
   * @return void
   * @throws Nothing (noexcept)
   * @note Uploads Y, U, V planes to their respective texture handles.
   */
  void upload(const decoder::DecodedFrame& frame);

  /**
   * @brief Uploads raw planar YUV420P spans with explicit dimensions.
   * @param [in] width Width of the texture in pixels.
   * @param [in] height Height of the texture in pixels.
   * @param [in] y_plane Pointer to Y plane data span.
   * @param [in] u_plane Pointer to U plane data span.
   * @param [in] v_plane Pointer to V plane data span.
   * @return void
   * @throws Nothing (noexcept)
   * @note Copies span data into GPU textures. Spans must remain valid until next upload or release.
   */
  void upload(int width, int height, std::span<const uint8_t> y_plane,
              std::span<const uint8_t> u_plane, std::span<const uint8_t> v_plane);
  void uploadNv12(int width, int height, std::span<const uint8_t> y_plane,
                  std::span<const uint8_t> uv_plane);
  [[nodiscard]] bool isNv12Active() const noexcept { return is_nv12_; }

  /**
   * @brief Binds Y, U, V textures to consecutive texture units starting from base_unit.
   * @param [in] base_unit Starting texture unit index.
   * @return void
   * @throws Nothing (noexcept)
   * @note Textures are bound to base_unit (Y), base_unit+1 (U), base_unit+2 (V).
   */
  void bind(unsigned int base_unit = 0) const noexcept;

  /**
   * @brief Unbinds textures from their texture units.
   * @param [in] base_unit Starting texture unit index.
   * @return void
   * @throws Nothing (noexcept)
   * @note Unbinds textures at base_unit, base_unit+1, base_unit+2 by binding 0.
   */
  void unbind(unsigned int base_unit = 0) const noexcept;

  unsigned int yTexture() const noexcept { return textures_[0]; }
  /**
   * @brief Returns the U texture handle.
   * @return unsigned int OpenGL U texture name.
   * @throws Nothing (noexcept)
   * @note Handle is valid only if isAllocated() returns true.
   */
  unsigned int uTexture() const noexcept { return textures_[1]; }
  /**
   * @brief Returns the V texture handle.
   * @return unsigned int OpenGL V texture name.
   * @throws Nothing (noexcept)
   * @note Handle is valid only if isAllocated() returns true.
   */
  unsigned int vTexture() const noexcept { return textures_[2]; }

  int width() const noexcept { return width_; }
  int height() const noexcept { return height_; }
  bool isAllocated() const noexcept { return textures_[0] != 0; }

  /**
   * @brief Explicitly releases OpenGL texture handles while context is current.
   * @return void
   * @throws Nothing (noexcept)
   * @note Must be called while OpenGL context is current. After release, textures are 0 and
   * isAllocated() returns false.
   */
  void release() noexcept;

 private:
  /**
   * @brief Array of three OpenGL texture handles for Y, U, V planes.
   * @note Initialized to zero.
   */
  unsigned int textures_[3]{0, 0, 0};
  /**
   * @brief Width of the texture in pixels. Initialized to zero.
   */
  int width_{0};
  /**
   * @brief Height of the texture in pixels. Initialized to zero.
   */
  int height_{0};
  bool is_nv12_{false};
};
}  // namespace iptv::renderer
