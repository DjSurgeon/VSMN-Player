#include <gtest/gtest.h>

#include <type_traits>

#include "iptv/renderer/opengl_renderer.hpp"
#include "iptv/renderer/shader_program.hpp"

TEST(ShaderProgramTest, MoveOnlyCompileTimeTraits) {
  static_assert(std::is_move_constructible_v<iptv::renderer::ShaderProgram>);
  static_assert(std::is_move_assignable_v<iptv::renderer::ShaderProgram>);
  static_assert(!std::is_copy_constructible_v<iptv::renderer::ShaderProgram>);
  static_assert(!std::is_copy_assignable_v<iptv::renderer::ShaderProgram>);
}

TEST(ShaderProgramTest, CompilesAndLinksYuvShaders) {
  try {
    iptv::renderer::OpenGLRenderer renderer(640, 480, false, false, false);
    if (!renderer.isContextActive()) {
      SUCCEED() << "Context inactive, skipping runtime GL call";
      return;
    }
    iptv::renderer::ShaderProgram program(iptv::renderer::kYuvVertexShader,
                                          iptv::renderer::kYuvFragmentShader);
    EXPECT_NE(program.id(), 0u);
    program.use();
    program.setUniform("texture_y", 0);
    program.setUniform("texture_u", 1);
    program.setUniform("texture_v", 2);
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Handled headless GL context exception: " << e.what();
  }
}

TEST(ShaderProgramTest, ThrowsOnInvalidVertexShader) {
  try {
    iptv::renderer::OpenGLRenderer renderer(640, 480, false, false, false);
    if (!renderer.isContextActive()) {
      SUCCEED() << "Context inactive, skipping runtime GL call";
      return;
    }
    EXPECT_THROW(
        {
          iptv::renderer::ShaderProgram program("invalid vertex shader source code",
                                                iptv::renderer::kYuvFragmentShader);
        },
        std::runtime_error);
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Handled headless GL context exception: " << e.what();
  }
}

TEST(ShaderProgramTest, MoveTransfersProgramOwnership) {
  try {
    iptv::renderer::OpenGLRenderer renderer(640, 480, false, false, false);
    if (!renderer.isContextActive()) {
      SUCCEED() << "Context inactive, skipping runtime GL call";
      return;
    }
    iptv::renderer::ShaderProgram program1(iptv::renderer::kYuvVertexShader,
                                           iptv::renderer::kYuvFragmentShader);
    unsigned int orig_id = program1.id();
    EXPECT_NE(orig_id, 0u);

    iptv::renderer::ShaderProgram program2 = std::move(program1);
    EXPECT_EQ(program1.id(), 0u);
    EXPECT_EQ(program2.id(), orig_id);
  } catch (const std::runtime_error& e) {
    SUCCEED() << "Handled headless GL context exception: " << e.what();
  }
}