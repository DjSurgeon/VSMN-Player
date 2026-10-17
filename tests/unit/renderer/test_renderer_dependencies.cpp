#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <SDL2/SDL.h>
#include <gtest/gtest.h>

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
    glewExperimental = GL_TRUE;
    GLenum err = glewInit();
    EXPECT_EQ(err, GLEW_OK);

    glfwWindowHint(GLFW_VISIBLE, GL_FALSE);
    GLFWwindow* window = glfwCreateWindow(1, 1, "test", nullptr, nullptr);
    if (window) {
        glfwMakeContextCurrent(window);
        glfwDestroyWindow(window);
    }
    glfwTerminate();
}