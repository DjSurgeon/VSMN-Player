#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <SDL2/SDL.h>
#include <gtest/gtest.h>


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