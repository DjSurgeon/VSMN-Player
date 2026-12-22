#pragma once

#include <memory>

struct GLFWwindow;

namespace iptv::gui {

/**
 * @brief RAII Pimpl owner of the Dear ImGui context and GLFW/OpenGL3 backends.
 *
 * Move-only and safe to shut down idempotently. Keeps ImGui and GLFW headers
 * out of the public API surface.
 */
class ImGuiOverlay {
 public:
  /** @brief Constructs an uninitialized overlay. */
  ImGuiOverlay();

  /** @brief Shuts down ImGui backends and destroys the context if initialized. */
  ~ImGuiOverlay();

  ImGuiOverlay(const ImGuiOverlay&) = delete;
  ImGuiOverlay& operator=(const ImGuiOverlay&) = delete;

  /** @brief Transfers ownership of the ImGui context. */
  ImGuiOverlay(ImGuiOverlay&& other) noexcept;

  /** @brief Transfers ownership of the ImGui context. */
  ImGuiOverlay& operator=(ImGuiOverlay&& other) noexcept;

  /**
   * @brief Creates the ImGui context and initializes GLFW + OpenGL3 backends.
   * @param window Active GLFWwindow with a current OpenGL 3.3+ context.
   * @throws std::invalid_argument if window is nullptr.
   * @throws std::runtime_error if ImGui or backend initialization fails.
   */
  void initialize(GLFWwindow* window);

  /** @brief Idempotently shuts down ImGui backends and destroys the context. */
  void shutdown() noexcept;

  /** @brief Returns true if the ImGui context and backends are currently initialized. */
  [[nodiscard]] bool isInitialized() const noexcept;

  /** @brief Starts a new ImGui frame (no-op if uninitialized). */
  void beginFrame();

  /** @brief Renders ImGui draw data over the current framebuffer, preserving GL_BLEND state. */
  void endFrame();

  /** @brief Returns true if ImGui currently captures mouse input. */
  [[nodiscard]] bool wantCaptureMouse() const noexcept;

  /** @brief Returns true if ImGui currently captures keyboard input. */
  [[nodiscard]] bool wantCaptureKeyboard() const noexcept;

 private:
  struct Impl;
  std::unique_ptr<Impl> pimpl_;
};

}  // namespace iptv::gui
