/**
 * @file opengl_renderer.hpp
 * @brief Header file for the OpenGLRenderer class, providing hardware-accelerated video rendering
 * using the OpenGL API.
 */

#pragma once

#include <functional>
#include <memory>

#include "iptv/decoder/decoded_frame.hpp"
#include "iptv/renderer/renderer_types.hpp"

struct GLFWwindow;

namespace iptv::renderer {

/**
 * @class iptv::renderer::OpenGLRenderer
 * @brief Hardware-accelerated video renderer using OpenGL.
 * @details Implements the IVideoRenderer interface to provide video rendering capabilities using
 * the OpenGL API. Supports configuration of display dimensions, vsync, fullscreen mode, and
 * visibility.
 * @inheritDoc
 */
class OpenGLRenderer {
 public:
  /**
   * @brief Constructs an OpenGLRenderer with specified display parameters.
   * @param[in] width  Initial window width in pixels.
   * @param[in] height Initial window height in pixels.
   * @param[in] fullscreen Whether to start in fullscreen mode.
   * @param[in] vsync Whether to enable vertical synchronization.
   * @param[in] visible Whether the window should be initially visible.
   * @note Initializes the OpenGL context and internal resources.
   */
  OpenGLRenderer(int width = 1920, int height = 1080, bool fullscreen = false, bool vsync = true,
                 bool visible = false);
  /**
   * @brief Destructs the OpenGLRenderer and releases the OpenGL context and resources.
   * @note Thread-safe. Destruction is deferred to the render thread if necessary.
   */
  ~OpenGLRenderer();

  OpenGLRenderer(const OpenGLRenderer&) = delete;
  OpenGLRenderer& operator=(const OpenGLRenderer&) = delete;

  /**
   * @brief Move constructor.
   * @param[in] other Renderer to move from.
   * @note Moves the unique_ptr<Impl> and associated OpenGL resources. State of @a other is left
   * valid but unspecified.
   */
  OpenGLRenderer(OpenGLRenderer&&) noexcept;
  /**
   * @brief Move assignment operator.
   * @param[in] other Renderer to move from.
   * @return Reference to this renderer.
   * @note Moves the unique_ptr<Impl> and associated OpenGL resources. State of @a other is left
   * valid but unspecified.
   */
  OpenGLRenderer& operator=(OpenGLRenderer&&) noexcept;

  /**
   * @brief Reinitializes the OpenGL renderer with new dimensions and frame rate.
   * @param[in] width New window width in pixels.
   * @param[in] height New window height in pixels.
   * @param[in] framerate Target frame rate in Hz.
   * @throws std::runtime_error If the OpenGL context cannot be recreated with the specified
   * parameters.
   * @note Destroys the existing context before creating a new one.
   */
  void initialize(int width, int height, double framerate);
  /**
   * @brief Renders a decoded video frame.
   * @param[in] frame The decoded video frame to render.
   * @note The frame ownership is transferred; the renderer copies required data internally.
   */
  void render(decoder::DecodedFrame frame);
  /**
   * @brief Returns performance statistics for the video renderer.
   * @return Statistics object containing frame counts, drop rates, and timing information.
   * @note Thread-safe. Returns the latest recorded statistics.
   */
  VideoRendererStats getVideoStats() const;

  /**
   * @brief Checks if the OpenGL rendering context is currently active.
   * @return True if the context is active, false otherwise.
   * @note This function is side-effect free and does not modify renderer state.
   */
  bool isContextActive() const noexcept;
  bool shouldClose() const noexcept;

  /** @brief Returns the underlying GLFWwindow handle, or nullptr if inactive. */
  [[nodiscard]] GLFWwindow* nativeWindow() const noexcept;

  /** @brief Registers an optional callback invoked after video draw and before swapBuffers. */
  void setOverlayCallback(std::function<void()> callback);
  /** @brief Redraws the last video quad (or black) plus ImGui overlay and swaps buffers. */
  void presentOverlayFrame();
  /** @brief Switches between windowed and borderless/GLFW fullscreen mode (no-op if inactive). */
  void setFullscreen(bool enabled);
  /** @brief Returns true if the window is currently in fullscreen mode. */
  [[nodiscard]] bool isFullscreen() const noexcept;

 private:
  /**
   * @class iptv::renderer::OpenGLRenderer::Impl
   * @brief Private implementation detail class for OpenGLRenderer.
   * @details Encapsulates the internal state and OpenGL resources managed by OpenGLRenderer using
   * the PIMPL idiom.
   */
  class Impl;
  /**
   * @brief Pointer to the private implementation of OpenGLRenderer.
   * @details Uses the PIMPL idiom to hide OpenGL-specific details and reduce compilation
   * dependencies.
   */
  std::unique_ptr<Impl> impl_;
};

}  // namespace iptv::renderer
