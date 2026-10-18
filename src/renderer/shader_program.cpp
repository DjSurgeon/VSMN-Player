#include "iptv/renderer/shader_program.hpp"
#include <GL/glew.h>
#include <stdexcept>
#include <string>
#include <vector>
#include <utility>

static GLuint compileShader(GLenum type, std::string_view source) {
  GLuint shader = glCreateShader(type);
  if (shader == 0) {
    throw std::runtime_error("Failed to allocate OpenGL shader object");
  }
  const char* src_ptr = source.data();
  const GLint src_len = static_cast<GLint>(source.size());
  glShaderSource(shader, 1, &src_ptr, &src_len);
  glCompileShader(shader);

  GLint success = 0;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
  if (!success) {
    GLint log_length = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &log_length);
    std::string info_log(log_length > 0 ? log_length : 512, '\0');
    glGetShaderInfoLog(shader, log_length, nullptr, info_log.data());
    glDeleteShader(shader);
    throw std::runtime_error("Shader compilation failed: " + info_log);
  }
  return shader;
}

namespace iptv::renderer {

ShaderProgram::ShaderProgram(std::string_view vertex_src, std::string_view fragment_src)
    : id_{0} {
  GLuint vs = compileShader(GL_VERTEX_SHADER, vertex_src);
  try {
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragment_src);
    id_ = glCreateProgram();
    if (id_ == 0) {
      glDeleteShader(vs);
      glDeleteShader(fs);
      throw std::runtime_error("Failed to allocate OpenGL program object");
    }
    glAttachShader(id_, vs);
    glAttachShader(id_, fs);
    glLinkProgram(id_);

    GLint success = 0;
    glGetProgramiv(id_, GL_LINK_STATUS, &success);
    if (!success) {
      GLint log_length = 0;
      glGetProgramiv(id_, GL_INFO_LOG_LENGTH, &log_length);
      std::string info_log(log_length > 0 ? log_length : 512, '\0');
      glGetProgramInfoLog(id_, log_length, nullptr, info_log.data());
      glDetachShader(id_, vs);
      glDetachShader(id_, fs);
      glDeleteShader(vs);
      glDeleteShader(fs);
      glDeleteProgram(id_);
      id_ = 0;
      throw std::runtime_error("Program link failed: " + info_log);
    }

    glDetachShader(id_, vs);
    glDetachShader(id_, fs);
    glDeleteShader(vs);
    glDeleteShader(fs);
  } catch (...) {
    if (vs != 0) {
      glDeleteShader(vs);
    }
    throw;
  }
}

ShaderProgram::~ShaderProgram() {
  if (id_ != 0) {
    glDeleteProgram(id_);
    id_ = 0;
  }
}

ShaderProgram::ShaderProgram(ShaderProgram&& other) noexcept : id_{other.id_} {
  other.id_ = 0;
}

ShaderProgram& ShaderProgram::operator=(ShaderProgram&& other) noexcept {
  if (this != &other) {
    if (id_ != 0) {
      glDeleteProgram(id_);
    }
    id_ = other.id_;
    other.id_ = 0;
  }
  return *this;
}

void ShaderProgram::use() const noexcept {
  if (id_ != 0) {
    glUseProgram(id_);
  }
}

void ShaderProgram::setUniform(std::string_view name, int value) {
  std::string null_terminated_name{name};
  GLint loc = glGetUniformLocation(id_, null_terminated_name.c_str());
  if (loc != -1) {
    glUniform1i(loc, value);
  }
}

void ShaderProgram::setUniform(std::string_view name, float value) {
  std::string null_terminated_name{name};
  GLint loc = glGetUniformLocation(id_, null_terminated_name.c_str());
  if (loc != -1) {
    glUniform1f(loc, value);
  }
}

}  // namespace iptv::renderer
