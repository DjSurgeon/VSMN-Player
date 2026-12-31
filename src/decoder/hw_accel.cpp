#include "iptv/decoder/hw_accel.hpp"

extern "C" {
#include <libavutil/buffer.h>
#include <libavutil/frame.h>
#include <libavutil/hwcontext.h>
}

#include <array>
#include <utility>

namespace iptv::decoder {

namespace {

[[nodiscard]] AVHWDeviceType toAvHwDeviceType(HwAccelMode mode) noexcept {
  switch (mode) {
    case HwAccelMode::Vaapi:
      return AV_HWDEVICE_TYPE_VAAPI;
    case HwAccelMode::Cuda:
      return AV_HWDEVICE_TYPE_CUDA;
    case HwAccelMode::VideoToolbox:
      return AV_HWDEVICE_TYPE_VIDEOTOOLBOX;
    case HwAccelMode::Off:
    case HwAccelMode::Auto:
      return AV_HWDEVICE_TYPE_NONE;
  }
  return AV_HWDEVICE_TYPE_NONE;
}

[[nodiscard]] HwAccelContext tryCreateDevice(HwAccelMode mode) noexcept {
  const AVHWDeviceType type = toAvHwDeviceType(mode);
  if (type == AV_HWDEVICE_TYPE_NONE) {
    return {};
  }
  AVBufferRef* ctx = nullptr;
  if (av_hwdevice_ctx_create(&ctx, type, nullptr, nullptr, 0) < 0 || ctx == nullptr) {
    return {};
  }
  return HwAccelContext(mode, ctx);
}

}  // namespace

std::string_view hwAccelModeName(HwAccelMode mode) noexcept {
  switch (mode) {
    case HwAccelMode::Off:
      return "off";
    case HwAccelMode::Auto:
      return "auto";
    case HwAccelMode::Vaapi:
      return "vaapi";
    case HwAccelMode::Cuda:
      return "cuda";
    case HwAccelMode::VideoToolbox:
      return "videotoolbox";
  }
  return "off";
}

HwAccelContext::HwAccelContext(HwAccelMode mode, AVBufferRef* device_ctx) noexcept
    : active_mode_(device_ctx ? mode : HwAccelMode::Off), device_ctx_(device_ctx) {}

HwAccelContext::~HwAccelContext() noexcept { reset(); }

HwAccelContext::HwAccelContext(HwAccelContext&& other) noexcept
    : active_mode_(std::exchange(other.active_mode_, HwAccelMode::Off)),
      device_ctx_(std::exchange(other.device_ctx_, nullptr)) {}

HwAccelContext& HwAccelContext::operator=(HwAccelContext&& other) noexcept {
  if (this != &other) {
    reset();
    active_mode_ = std::exchange(other.active_mode_, HwAccelMode::Off);
    device_ctx_ = std::exchange(other.device_ctx_, nullptr);
  }
  return *this;
}

void HwAccelContext::reset() noexcept {
  if (device_ctx_ != nullptr) {
    av_buffer_unref(&device_ctx_);
    device_ctx_ = nullptr;
  }
  active_mode_ = HwAccelMode::Off;
}

HwAccelContext probeHardwareDecoder(HwAccelMode requested) noexcept {
  if (requested == HwAccelMode::Off) {
    return {};
  }
  if (requested != HwAccelMode::Auto) {
    return tryCreateDevice(requested);
  }
#if defined(__APPLE__)
  constexpr std::array<HwAccelMode, 1> kOrder = {HwAccelMode::VideoToolbox};
#elif defined(__linux__)
  constexpr std::array<HwAccelMode, 2> kOrder = {HwAccelMode::Vaapi, HwAccelMode::Cuda};
#else
  constexpr std::array<HwAccelMode, 1> kOrder = {HwAccelMode::Cuda};
#endif
  for (HwAccelMode candidate : kOrder) {
    HwAccelContext ctx = tryCreateDevice(candidate);
    if (ctx.isActive()) {
      return ctx;
    }
  }
  return {};
}

bool transferHwFrameToSoftware(const AVFrame* hw_frame, AVFrame* sw_frame) noexcept {
  if (hw_frame == nullptr || sw_frame == nullptr) {
    return false;
  }
  return av_hwframe_transfer_data(sw_frame, hw_frame, 0) == 0;
}

}  // namespace iptv::decoder
