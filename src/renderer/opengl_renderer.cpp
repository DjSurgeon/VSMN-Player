#include "iptv/renderer/opengl_renderer.hpp"

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <atomic>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <utility>

#include "iptv/renderer/shader_program.hpp"
#include "iptv/renderer/yuv_texture_manager.hpp"

static void checkOpenGLError(const char* operation) noexcept {
  GLenum err;
  while ((err = glGetError()) != GL_NO_ERROR) {
    (void)operation;
    (void)err;
  }
}

namespace iptv::renderer {

static std::atomic<int> s_glfw_ref_count{0};
static std::mutex s_glfw_mutex;

class OpenGLRenderer::Impl {
 public:
  int width{1920};
  int height{1080};
  int last_frame_width{0};
  int last_frame_height{0};
  bool vsync{true};
  bool is_context_active{false};
  std::function<void()> overlay_callback_;
  bool is_fullscreen{false};
  int saved_x{100}, saved_y{100}, saved_w{1280}, saved_h{720};
  GLFWwindow* window{nullptr};
  VideoRendererStats stats{};

  std::unique_ptr<ShaderProgram> shader_program;
  YuvTextureManager texture_manager;
  GLuint vao{0};
  GLuint vbo{0};

  Impl(int w, int h, bool fullscreen, bool vsync_enabled, bool visible);
  ~Impl();
};

OpenGLRenderer::Impl::Impl(int w, int h, bool fullscreen, bool vsync_enabled, bool visible)
    : width{w}, height{h}, vsync{vsync_enabled}, is_context_active{false} {
  {
    std::lock_guard<std::mutex> lock{s_glfw_mutex};
    if (s_glfw_ref_count == 0) {
      if (!glfwInit()) {
        throw std::runtime_error("Failed to initialize GLFW");
      }
    }
    s_glfw_ref_count++;
  }

  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  glfwWindowHint(GLFW_VISIBLE, visible ? GLFW_TRUE : GLFW_FALSE);

  window = glfwCreateWindow(w, h, "VSMN Player", fullscreen ? glfwGetPrimaryMonitor() : nullptr,
                            nullptr);
  if (!window) {
    std::lock_guard<std::mutex> lock{s_glfw_mutex};
    s_glfw_ref_count--;
    if (s_glfw_ref_count == 0) {
      glfwTerminate();
    }
    throw std::runtime_error("Failed to create GLFW window");
  }

  glfwMakeContextCurrent(window);

  glewExperimental = GL_TRUE;
  GLenum err = glewInit();
  if (err != GLEW_OK) {
    glfwMakeContextCurrent(nullptr);
    glfwDestroyWindow(window);
    window = nullptr;
    {
      std::lock_guard<std::mutex> lock{s_glfw_mutex};
      s_glfw_ref_count--;
      if (s_glfw_ref_count == 0) {
        glfwTerminate();
      }
    }
    throw std::runtime_error("Failed to initialize GLEW");
  }

  if (vsync_enabled) {
    glfwSwapInterval(1);
  } else {
    glfwSwapInterval(0);
  }

  is_context_active = true;

  shader_program = std::make_unique<ShaderProgram>(kYuvVertexShader, kYuvFragmentShader);

  const float quad_vertices[] = {
      -1.0f, 1.0f, 0.0f, 0.0f, -1.0f, -1.0f, 0.0f, 1.0f, 1.0f, -1.0f, 1.0f, 1.0f,

      -1.0f, 1.0f, 0.0f, 0.0f, 1.0f,  -1.0f, 1.0f, 1.0f, 1.0f, 1.0f,  1.0f, 0.0f};
  glGenVertexArrays(1, &vao);
  glGenBuffers(1, &vbo);
  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferData(GL_ARRAY_BUFFER, sizeof(quad_vertices), quad_vertices, GL_STATIC_DRAW);

  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(0));

  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                        reinterpret_cast<void*>(2 * sizeof(float)));

  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindVertexArray(0);
}

OpenGLRenderer::Impl::~Impl() {
  if (window) {
    glfwMakeContextCurrent(window);
    if (vao != 0) {
      glDeleteVertexArrays(1, &vao);
      vao = 0;
    }
    if (vbo != 0) {
      glDeleteBuffers(1, &vbo);
      vbo = 0;
    }
    texture_manager.release();
    shader_program.reset();
    glfwMakeContextCurrent(nullptr);
    glfwDestroyWindow(window);
    window = nullptr;
    is_context_active = false;
  }
  std::lock_guard<std::mutex> lock{s_glfw_mutex};
  s_glfw_ref_count--;
  if (s_glfw_ref_count == 0) {
    glfwTerminate();
  }
}

OpenGLRenderer::OpenGLRenderer(int width, int height, bool fullscreen, bool vsync, bool visible)
    : impl_(std::make_unique<Impl>(width, height, fullscreen, vsync, visible)) {}

OpenGLRenderer::~OpenGLRenderer() = default;

OpenGLRenderer::OpenGLRenderer(OpenGLRenderer&&) noexcept = default;
OpenGLRenderer& OpenGLRenderer::operator=(OpenGLRenderer&&) noexcept = default;

void OpenGLRenderer::initialize(int width, int height, double framerate) {
  if (impl_) {
    impl_->width = width;
    impl_->height = height;
    impl_->stats.current_fps = framerate;
  }
}

void OpenGLRenderer::render(decoder::DecodedFrame frame) {
  if (!impl_ || !impl_->is_context_active || !impl_->window) {
    return;
  }
  if (frame.media_type != decoder::MediaType::Video || frame.data.empty() || frame.width <= 0 ||
      frame.height <= 0 || impl_->width <= 0 || impl_->height <= 0) {
    return;
  }

  glfwMakeContextCurrent(impl_->window);
  checkOpenGLError("pre-render");

  glViewport(0, 0, impl_->width, impl_->height);
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);

  const auto vp =
      calculateLetterboxViewport(impl_->width, impl_->height, frame.width, frame.height);
  glViewport(vp.x, vp.y, vp.width, vp.height);

  impl_->texture_manager.upload(frame);
  impl_->last_frame_width = frame.width;
  impl_->last_frame_height = frame.height;

  impl_->shader_program->use();
  impl_->texture_manager.bind(0);
  impl_->shader_program->setUniform("texture_y", 0);
  impl_->shader_program->setUniform("texture_u", 1);
  impl_->shader_program->setUniform("texture_v", 2);

  glBindVertexArray(impl_->vao);
  glDrawArrays(GL_TRIANGLES, 0, 6);
  glBindVertexArray(0);

  if (impl_->overlay_callback_) {
    impl_->overlay_callback_();
  }
  glfwSwapBuffers(impl_->window);
  glfwPollEvents();
  impl_->stats.frames_rendered++;
  checkOpenGLError("post-render");
}

VideoRendererStats OpenGLRenderer::getVideoStats() const {
  if (impl_) {
    return impl_->stats;
  }
  return {};
}

bool OpenGLRenderer::isContextActive() const noexcept { return impl_ && impl_->is_context_active; }

bool OpenGLRenderer::shouldClose() const noexcept {
  if (!impl_ || !impl_->window) {
    return false;
  }
  glfwPollEvents();
  return glfwWindowShouldClose(impl_->window) != 0;
}

GLFWwindow* OpenGLRenderer::nativeWindow() const noexcept {
  return impl_ ? impl_->window : nullptr;
}

void OpenGLRenderer::setOverlayCallback(std::function<void()> callback) {
  if (impl_) {
    impl_->overlay_callback_ = std::move(callback);
  }
}

void OpenGLRenderer::presentOverlayFrame() {
  if (!impl_ || !impl_->is_context_active || !impl_->window) {
    return;
  }
  glfwMakeContextCurrent(impl_->window);
  glViewport(0, 0, impl_->width, impl_->height);
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);
  if (impl_->last_frame_width > 0 && impl_->last_frame_height > 0 && impl_->shader_program) {
    const auto vp = calculateLetterboxViewport(impl_->width, impl_->height, impl_->last_frame_width,
                                               impl_->last_frame_height);
    glViewport(vp.x, vp.y, vp.width, vp.height);
    impl_->shader_program->use();
    impl_->texture_manager.bind(0);
    impl_->shader_program->setUniform("texture_y", 0);
    impl_->shader_program->setUniform("texture_u", 1);
    impl_->shader_program->setUniform("texture_v", 2);
    glBindVertexArray(impl_->vao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
  }
  if (impl_->overlay_callback_) {
    impl_->overlay_callback_();
  }
  glfwSwapBuffers(impl_->window);
  glfwPollEvents();
}

void OpenGLRenderer::setFullscreen(bool enabled) {
  if (!impl_ || !impl_->is_context_active || !impl_->window || impl_->is_fullscreen == enabled) {
    return;
  }
  if (enabled) {
    glfwGetWindowPos(impl_->window, &impl_->saved_x, &impl_->saved_y);
    glfwGetWindowSize(impl_->window, &impl_->saved_w, &impl_->saved_h);
    GLFWmonitor* mon = glfwGetPrimaryMonitor();
    if (mon == nullptr) {
      return;
    }
    const GLFWvidmode* mode = glfwGetVideoMode(mon);
    if (mode == nullptr) {
      return;
    }
    glfwSetWindowMonitor(impl_->window, mon, 0, 0, mode->width, mode->height, mode->refreshRate);
    impl_->width = mode->width;
    impl_->height = mode->height;
  } else {
    glfwSetWindowMonitor(impl_->window, nullptr, impl_->saved_x, impl_->saved_y, impl_->saved_w,
                         impl_->saved_h, 0);
    impl_->width = impl_->saved_w;
    impl_->height = impl_->saved_h;
  }
  impl_->is_fullscreen = enabled;
}

bool OpenGLRenderer::isFullscreen() const noexcept { return impl_ ? impl_->is_fullscreen : false; }

}  // namespace iptv::renderer
