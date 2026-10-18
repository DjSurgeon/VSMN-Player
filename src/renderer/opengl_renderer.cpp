#include "iptv/renderer/opengl_renderer.hpp"

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <atomic>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace iptv::renderer {

static std::atomic<int> s_glfw_ref_count{0};
static std::mutex s_glfw_mutex;

class OpenGLRenderer::Impl {
 public:
  int width{1920};
  int height{1080};
  bool vsync{true};
  bool is_context_active{false};
  GLFWwindow* window{nullptr};
  VideoRendererStats stats{};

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
}

OpenGLRenderer::Impl::~Impl() {
  if (window) {
    glfwMakeContextCurrent(window);
    // GL resources cleanup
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
  (void)frame;
  if (impl_) {
    impl_->stats.frames_rendered++;
  }
}

VideoRendererStats OpenGLRenderer::getVideoStats() const {
  if (impl_) {
    return impl_->stats;
  }
  return {};
}

bool OpenGLRenderer::isContextActive() const noexcept { return impl_ && impl_->is_context_active; }

}  // namespace iptv::renderer