/**
 * @file shader_program.hpp
 * @brief RAII wrapper and shader source constants for OpenGL YUV rendering.
 * @details Provides a move-only ShaderProgram class for managing OpenGL shader
 * program compilation and linking, along with default vertex and fragment shaders
 * for full-screen quad rendering in YUV420P format.
 */
#pragma once

#include <string_view>

namespace iptv::renderer {

/**
 * @class ShaderProgram
 * @brief RAII wrapper for OpenGL Shader Programs.
 * @details Manages compilation, linking, and uniform dispatching for vertex/fragment
 * shaders. Move-only semantics to ensure single ownership of OpenGL program handles.
 */
class ShaderProgram {
 public:
  /**
   * @brief Constructs a ShaderProgram from vertex and fragment shader source strings.
   * @param[in] vertex_src GlSL source code for the vertex shader.
   * @param[in] fragment_src GlSL source code for the fragment shader.
   */
  ShaderProgram(std::string_view vertex_src, std::string_view fragment_src);
  /**
   * @brief Destroys the ShaderProgram and releases the OpenGL program handle.
   * @throws Nothing (noexcept).
   */
  ~ShaderProgram();

  /**
   * @brief Move-constructs a ShaderProgram from another instance.
   * @param[in,out] other The ShaderProgram to move from; state is transferred from.
   * @note After this operation, other.id() returns 0.
   */
  ShaderProgram(ShaderProgram&& other) noexcept;
  /**
   * @brief Move-assigns another ShaderProgram into this instance.
   * @param[in,out] other The ShaderProgram to move from.
   * @return Reference to this ShaderProgram.
   * @note After this operation, other.id() returns 0.
   */
  ShaderProgram& operator=(ShaderProgram&& other) noexcept;

  /**
   * @brief Activates this ShaderProgram as the current OpenGL program.
   * @note Must be called before setting uniforms or rendering.
   * @throws Nothing (noexcept).
   */
  void use() const noexcept;
  /**
   * @brief Returns the OpenGL program handle ID.
   * @return The unsigned int OpenGL program name.
   */
  unsigned int id() const noexcept { return id_; }

  /**
   * @brief Sets a uniform integer variable for the currently active shader program.
   * @param[in] name The name of the uniform variable.
   * @param[in] value The integer value to assign.
   */
  void setUniform(std::string_view name, int value);

  /**
   * @brief Sets a uniform floating-point variable for the currently active shader program.
   * @param[in] name The name of the uniform variable.
   * @param[in] value The floating-point value to assign.
   */
  void setUniform(std::string_view name, float value);

 private:
  /**
   * @brief OpenGL program handle ID.
   * @note Initialized to 0; set upon successful construction.
   */
  unsigned int id_{0};
};

/**
 * @brief Default vertex shader for full-screen quad rendering in normalized device coordinates.
 * @details GlSl source defining a full-screen quad with position and texture coordinate
 * attributes. Uses core profile version 330.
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
 * @details GlSl source performing YUV to RGB color space conversion using BT.601
 * coefficients, sampling from three texture units and outputting clamped RGB values.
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
