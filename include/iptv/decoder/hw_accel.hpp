#pragma once

#include <string_view>

struct AVBufferRef;
struct AVFrame;

namespace iptv::decoder {

/** @brief Requested or active hardware video decoding backend. */
enum class HwAccelMode { Off, Auto, Vaapi, Cuda, VideoToolbox };

/** @brief Returns a lowercase human-readable name for a hardware accel mode. */
[[nodiscard]] std::string_view hwAccelModeName(HwAccelMode mode) noexcept;

/** @brief RAII move-only owner of an FFmpeg AVHWDeviceContext buffer reference. */
class HwAccelContext {
 public:
  HwAccelContext() noexcept = default;
  HwAccelContext(HwAccelMode mode, AVBufferRef* device_ctx) noexcept;
  ~HwAccelContext() noexcept;

  HwAccelContext(const HwAccelContext&) = delete;
  HwAccelContext& operator=(const HwAccelContext&) = delete;
  HwAccelContext(HwAccelContext&&) noexcept;
  HwAccelContext& operator=(HwAccelContext&& other) noexcept;

  [[nodiscard]] HwAccelMode activeMode() const noexcept { return active_mode_; }
  [[nodiscard]] bool isActive() const noexcept {
    return device_ctx_ != nullptr && active_mode_ != HwAccelMode::Off;
  }
  [[nodiscard]] AVBufferRef* deviceCtx() const noexcept { return device_ctx_; }

 private:
  void reset() noexcept;

  HwAccelMode active_mode_{HwAccelMode::Off};
  AVBufferRef* device_ctx_{nullptr};
};

/** @brief Probes and creates a hardware device context, falling back to Off (CPU) on failure. */
[[nodiscard]] HwAccelContext probeHardwareDecoder(HwAccelMode requested) noexcept;

/** @brief Transfers a hardware-decoded AVFrame into a software AVFrame (NV12/YUV420P). */
[[nodiscard]] bool transferHwFrameToSoftware(const AVFrame* hw_frame, AVFrame* sw_frame) noexcept;

}  // namespace iptv::decoder
