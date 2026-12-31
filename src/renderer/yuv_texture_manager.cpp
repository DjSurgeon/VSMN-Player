#include "iptv/renderer/yuv_texture_manager.hpp"

#include <GL/glew.h>

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "iptv/renderer/nv12_layout.hpp"

namespace iptv::renderer {

YuvTextureManager::YuvTextureManager() = default;

YuvTextureManager::~YuvTextureManager() { release(); }

void YuvTextureManager::release() noexcept {
  if (textures_[0] != 0 || textures_[1] != 0 || textures_[2] != 0) {
    glDeleteTextures(3, textures_);
    textures_[0] = 0;
    textures_[1] = 0;
    textures_[2] = 0;
  }
  width_ = 0;
  height_ = 0;
  is_nv12_ = false;
}

YuvTextureManager::YuvTextureManager(YuvTextureManager&& other) noexcept
    : width_{other.width_}, height_{other.height_} {
  textures_[0] = other.textures_[0];
  textures_[1] = other.textures_[1];
  textures_[2] = other.textures_[2];
  other.textures_[0] = 0;
  other.textures_[1] = 0;
  other.textures_[2] = 0;
  other.width_ = 0;
  other.height_ = 0;
}

YuvTextureManager& YuvTextureManager::operator=(YuvTextureManager&& other) noexcept {
  if (this != &other) {
    release();
    textures_[0] = other.textures_[0];
    textures_[1] = other.textures_[1];
    textures_[2] = other.textures_[2];
    width_ = other.width_;
    height_ = other.height_;
    other.textures_[0] = 0;
    other.textures_[1] = 0;
    other.textures_[2] = 0;
    other.width_ = 0;
    other.height_ = 0;
  }
  return *this;
}

void YuvTextureManager::allocate(int width, int height) {
  if (width <= 0 || height <= 0) {
    throw std::invalid_argument("Texture dimensions must be positive");
  }
  if (isAllocated() && width_ == width && height_ == height) {
    return;
  }
  release();
  glGenTextures(3, textures_);
  if (textures_[0] == 0 || textures_[1] == 0 || textures_[2] == 0) {
    release();
    throw std::runtime_error("Failed to allocate OpenGL textures");
  }
  width_ = width;
  height_ = height;
  const int chroma_width = (width + 1) / 2;
  const int chroma_height = (height + 1) / 2;

  const GLuint tex_ids[3] = {textures_[0], textures_[1], textures_[2]};
  const int tex_widths[3] = {width, chroma_width, chroma_width};
  const int tex_heights[3] = {height, chroma_height, chroma_height};

  for (int i = 0; i < 3; ++i) {
    glBindTexture(GL_TEXTURE_2D, tex_ids[i]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, tex_widths[i], tex_heights[i], 0, GL_RED,
                 GL_UNSIGNED_BYTE, nullptr);
  }
  glBindTexture(GL_TEXTURE_2D, 0);
}

void YuvTextureManager::upload(int width, int height, std::span<const uint8_t> y_plane,
                               std::span<const uint8_t> u_plane, std::span<const uint8_t> v_plane) {
  allocate(width, height);
  const int chroma_width = (width + 1) / 2;
  const int chroma_height = (height + 1) / 2;
  const size_t y_expected = static_cast<size_t>(width) * height;
  const size_t uv_expected = static_cast<size_t>(chroma_width) * chroma_height;

  if (y_plane.size() < y_expected || u_plane.size() < uv_expected || v_plane.size() < uv_expected) {
    throw std::invalid_argument("YUV plane span size smaller than expected plane dimensions");
  }

  GLint prev_alignment = 4;
  glGetIntegerv(GL_UNPACK_ALIGNMENT, &prev_alignment);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

  glBindTexture(GL_TEXTURE_2D, textures_[0]);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RED, GL_UNSIGNED_BYTE, y_plane.data());

  glBindTexture(GL_TEXTURE_2D, textures_[1]);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, chroma_width, chroma_height, GL_RED, GL_UNSIGNED_BYTE,
                  u_plane.data());

  glBindTexture(GL_TEXTURE_2D, textures_[2]);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, chroma_width, chroma_height, GL_RED, GL_UNSIGNED_BYTE,
                  v_plane.data());

  glBindTexture(GL_TEXTURE_2D, 0);
  glPixelStorei(GL_UNPACK_ALIGNMENT, prev_alignment);
}

void YuvTextureManager::uploadNv12(int width, int height, std::span<const uint8_t> y_plane,
                                   std::span<const uint8_t> uv_plane) {
  const Nv12PlaneLayout layout = computeNv12PlaneLayout(width, height);
  if (!layout.valid) {
    throw std::invalid_argument("Invalid NV12 texture dimensions");
  }
  if (y_plane.size() < layout.y_size || uv_plane.size() < layout.uv_size) {
    throw std::invalid_argument("NV12 plane span size smaller than expected plane dimensions");
  }
  if (!isAllocated() || width_ != width || height_ != height || !is_nv12_) {
    release();
    glGenTextures(3, textures_);
    if (textures_[0] == 0 || textures_[1] == 0 || textures_[2] == 0) {
      release();
      throw std::runtime_error("Failed to allocate OpenGL NV12 textures");
    }
    width_ = width;
    height_ = height;
    is_nv12_ = true;
    for (int i = 0; i < 2; ++i) {
      glBindTexture(GL_TEXTURE_2D, textures_[i]);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
      const GLenum fmt = (i == 0) ? GL_RED : GL_RG;
      const int w = (i == 0) ? width : layout.uv_width;
      const int h = (i == 0) ? height : layout.uv_height;
      glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, fmt, GL_UNSIGNED_BYTE, nullptr);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
  }
  GLint prev_alignment = 4;
  glGetIntegerv(GL_UNPACK_ALIGNMENT, &prev_alignment);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glBindTexture(GL_TEXTURE_2D, textures_[0]);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RED, GL_UNSIGNED_BYTE, y_plane.data());
  glBindTexture(GL_TEXTURE_2D, textures_[1]);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, layout.uv_width, layout.uv_height, GL_RG,
                  GL_UNSIGNED_BYTE, uv_plane.data());
  glBindTexture(GL_TEXTURE_2D, 0);
  glPixelStorei(GL_UNPACK_ALIGNMENT, prev_alignment);
}

void YuvTextureManager::upload(const decoder::DecodedFrame& frame) {
  if (frame.pixel_format == decoder::PixelFormat::NV12) {
    const Nv12PlaneViews views = splitNv12Buffer(frame.data, frame.width, frame.height);
    if (!views.valid) {
      throw std::invalid_argument("DecodedFrame data size smaller than expected NV12 dimensions");
    }
    uploadNv12(frame.width, frame.height, views.y, views.uv);
    return;
  }
  const int width = frame.width;
  const int height = frame.height;
  const int chroma_width = (width + 1) / 2;
  const int chroma_height = (height + 1) / 2;
  const size_t y_size = static_cast<size_t>(width) * height;
  const size_t uv_size = static_cast<size_t>(chroma_width) * chroma_height;
  const size_t total_expected = y_size + (2 * uv_size);

  if (frame.data.size() < total_expected) {
    throw std::invalid_argument("DecodedFrame data size smaller than expected YUV420P dimensions");
  }

  std::span<const uint8_t> y_plane(frame.data.data(), y_size);
  std::span<const uint8_t> u_plane(frame.data.data() + y_size, uv_size);
  std::span<const uint8_t> v_plane(frame.data.data() + y_size + uv_size, uv_size);

  upload(width, height, y_plane, u_plane, v_plane);
}

void YuvTextureManager::bind(unsigned int base_unit) const noexcept {
  if (!isAllocated())
    return;
  glActiveTexture(GL_TEXTURE0 + base_unit);
  glBindTexture(GL_TEXTURE_2D, textures_[0]);
  glActiveTexture(GL_TEXTURE0 + base_unit + 1);
  glBindTexture(GL_TEXTURE_2D, textures_[1]);
  glActiveTexture(GL_TEXTURE0 + base_unit + 2);
  glBindTexture(GL_TEXTURE_2D, textures_[2]);
}

void YuvTextureManager::unbind(unsigned int base_unit) const noexcept {
  glActiveTexture(GL_TEXTURE0 + base_unit);
  glBindTexture(GL_TEXTURE_2D, 0);
  glActiveTexture(GL_TEXTURE0 + base_unit + 1);
  glBindTexture(GL_TEXTURE_2D, 0);
  glActiveTexture(GL_TEXTURE0 + base_unit + 2);
  glBindTexture(GL_TEXTURE_2D, 0);
}

}  // namespace iptv::renderer