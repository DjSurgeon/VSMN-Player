#include "iptv/gui/imgui_overlay.hpp"

#include <GL/glew.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <stdexcept>
#include <utility>

namespace iptv::gui {

struct ImGuiOverlay::Impl {
  ImGuiContext* context{nullptr};
  bool glfw_initialized{false};
  bool opengl3_initialized{false};
};

ImGuiOverlay::ImGuiOverlay() : pimpl_(std::make_unique<Impl>()) {}

ImGuiOverlay::~ImGuiOverlay() { shutdown(); }

ImGuiOverlay::ImGuiOverlay(ImGuiOverlay&& other) noexcept = default;

ImGuiOverlay& ImGuiOverlay::operator=(ImGuiOverlay&& other) noexcept {
  if (this != &other) {
    shutdown();
    pimpl_ = std::move(other.pimpl_);
  }
  return *this;
}

void ImGuiOverlay::initialize(GLFWwindow* window) {
  if (window == nullptr) {
    throw std::invalid_argument("ImGuiOverlay::initialize: window must not be null");
  }
  if (!pimpl_) {
    pimpl_ = std::make_unique<Impl>();
  }
  if (pimpl_->opengl3_initialized) {
    return;
  }

  IMGUI_CHECKVERSION();
  pimpl_->context = ImGui::CreateContext();
  if (pimpl_->context == nullptr) {
    throw std::runtime_error("ImGuiOverlay::initialize: ImGui::CreateContext failed");
  }
  ImGui::SetCurrentContext(pimpl_->context);
  ImGui::StyleColorsDark();

  if (!ImGui_ImplGlfw_InitForOpenGL(window, true)) {
    shutdown();
    throw std::runtime_error("ImGuiOverlay::initialize: ImGui_ImplGlfw_InitForOpenGL failed");
  }
  pimpl_->glfw_initialized = true;

  if (!ImGui_ImplOpenGL3_Init("#version 330")) {
    shutdown();
    throw std::runtime_error("ImGuiOverlay::initialize: ImGui_ImplOpenGL3_Init failed");
  }
  pimpl_->opengl3_initialized = true;
}

void ImGuiOverlay::shutdown() noexcept {
  if (!pimpl_) {
    return;
  }
  if (pimpl_->context != nullptr) {
    ImGui::SetCurrentContext(pimpl_->context);
  }
  if (pimpl_->opengl3_initialized) {
    ImGui_ImplOpenGL3_Shutdown();
    pimpl_->opengl3_initialized = false;
  }
  if (pimpl_->glfw_initialized) {
    ImGui_ImplGlfw_Shutdown();
    pimpl_->glfw_initialized = false;
  }
  if (pimpl_->context != nullptr) {
    ImGui::DestroyContext(pimpl_->context);
    pimpl_->context = nullptr;
  }
}

bool ImGuiOverlay::isInitialized() const noexcept {
  return pimpl_ != nullptr && pimpl_->context != nullptr && pimpl_->glfw_initialized &&
         pimpl_->opengl3_initialized;
}

void ImGuiOverlay::beginFrame() {
  if (!isInitialized()) {
    return;
  }
  ImGui::SetCurrentContext(pimpl_->context);
  ImGui_ImplOpenGL3_NewFrame();
  ImGui_ImplGlfw_NewFrame();
  ImGui::NewFrame();
}

void ImGuiOverlay::endFrame() {
  if (!isInitialized()) {
    return;
  }
  ImGui::SetCurrentContext(pimpl_->context);
  ImGui::Render();
  const GLboolean prev_blend = glIsEnabled(GL_BLEND);
  ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
  if (prev_blend) {
    glEnable(GL_BLEND);
  } else {
    glDisable(GL_BLEND);
  }
}

bool ImGuiOverlay::wantCaptureMouse() const noexcept {
  if (!isInitialized()) {
    return false;
  }
  ImGui::SetCurrentContext(pimpl_->context);
  return ImGui::GetIO().WantCaptureMouse;
}

bool ImGuiOverlay::wantCaptureKeyboard() const noexcept {
  if (!isInitialized()) {
    return false;
  }
  ImGui::SetCurrentContext(pimpl_->context);
  return ImGui::GetIO().WantCaptureKeyboard;
}

}  // namespace iptv::gui
