#pragma once

#include <string_view>

namespace iptv::renderer {

/**
 * @brief RAII wrapper for OpenGL Shader Programs.
 * 
 * Manages compilation, linking, and uniform dispatching for vertex/fragment shaders.
 * Move-only semantics to ensure single ownership of OpenGL program handles.
 */
class ShaderProgram {
 public:
  ShaderProgram(std::string_view vertex_src, std::string_view fragment_src);
  ~ShaderProgram();

  ShaderProgram(const ShaderProgram&) = delete;
  ShaderProgram& operator=(const ShaderProgram&) = delete;

  ShaderProgram(ShaderProgram&& other) noexcept;
  ShaderProgram& operator=(ShaderProgram&& other) noexcept;

  void use() const noexcept;
  unsigned int id() const noexcept { return id_; }

  void setUniform(std::string_view name, int value);
  void setUniform(std::string_view name, float value);

 private:
  unsigned int id_{0};
};

/**
 * @brief Default vertex shader for full-screen quad rendering in normalized device coordinates.
 */
inline constexpr std::string_view kYuvVertexShader = R"glsl(
#version 330 core
layout (location = 0) in vec2 a_pos;
layout (location = 1) in vec2 a_tex_coord;

out vec2 v_tex_coord;

void main() {
  gl_Position = vec4(a_pos, 0.0, 1.0);
  v_tex_coord = a_tex_coord;
}
)glsl";

/**
 * @brief BT.601 YUV420P to RGB fragment shader with clamped color output.
 */
inline constexpr std::string_view kYuvFragmentShader = R"glsl(
#version 330 core
in vec2 v_tex_coord;
out vec4 frag_color;

uniform sampler2D texture_y;
uniform sampler2D texture_u;
uniform sampler2D texture_v;

void main() {
  vec3 yuv;
  yuv.x = texture(texture_y, v_tex_coord).r;
  yuv.y = texture(texture_u, v_tex_coord).r - 0.5;
  yuv.z = texture(texture_v, v_tex_coord).r - 0.5;

  vec3 rgb;
  rgb.r = yuv.x + 1.402 * yuv.z;
  rgb.g = yuv.x - 0.344136 * yuv.y - 0.714136 * yuv.z;
  rgb.b = yuv.x + 1.772 * yuv.y;

  frag_color = vec4(clamp(rgb, 0.0, 1.0), 1.0);
}
)glsl";

}  // namespace iptv::renderer
