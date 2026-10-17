#pragma once

#include <memory>

#include "iptv/renderer/i_video_renderer.hpp"
#include "iptv/renderer/renderer_types.hpp"

namespace iptv::renderer {

class OpenGLRenderer : public IVideoRenderer {
 public:
  OpenGLRenderer(int width = 1920, int height = 1080, bool fullscreen = false, bool vsync = true,
                 bool visible = false);
  ~OpenGLRenderer() override;

  OpenGLRenderer(const OpenGLRenderer&) = delete;
  OpenGLRenderer& operator=(const OpenGLRenderer&) = delete;

  OpenGLRenderer(OpenGLRenderer&&) noexcept = default;
  OpenGLRenderer& operator=(OpenGLRenderer&&) noexcept = default;

  void initialize(int width, int height, double framerate) override;
  void render(decoder::DecodedFrame frame) override;
  VideoRendererStats getVideoStats() const override;

  bool isContextActive() const noexcept;

 private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace iptv::renderer