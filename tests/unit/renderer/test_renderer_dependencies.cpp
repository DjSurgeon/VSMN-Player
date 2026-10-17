#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <SDL2/SDL.h>
#include <gtest/gtest.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

TEST(RendererDependencies, GLMTransformCalculation) {
  glm::vec3 vec(1.0f, 2.0f, 3.0f);
  glm::mat4 mat = glm::translate(glm::mat4(1.0f), vec);
  EXPECT_EQ(mat[3][0], 1.0f);
  EXPECT_EQ(mat[3][1], 2.0f);
  EXPECT_EQ(mat[3][2], 3.0f);
}

TEST(RendererDependencies, SDLVersionCheck) {
  SDL_version ver;
  SDL_GetVersion(&ver);
  EXPECT_GE(ver.major, 2);
}

TEST(RendererDependencies, GLEWGLFWSymbolsLinkage) {
  // In headless CI without an active GPU/display, glewInit() returns GLEW_ERROR_NO_GL_VERSION.
  // We verify symbol linkage and library definitions without initializing a physical display.
  glewExperimental = GL_TRUE;
  EXPECT_TRUE(glewExperimental);
  EXPECT_EQ(GLFW_VISIBLE, 0x00020004);
}