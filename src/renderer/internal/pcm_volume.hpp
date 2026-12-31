#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>

namespace iptv::renderer::internal {

/** @brief Clamps an audio gain value to [0.0f, 1.0f], mapping NaN to 0.0f. */
[[nodiscard]] inline float clampAudioVolume(float v) noexcept {
  return std::isnan(v) ? 0.0f : std::clamp(v, 0.0f, 1.0f);
}

/** @brief Scales signed 16-bit PCM samples in-place by clamped linear volume. */
inline void applyVolumeS16(std::span<int16_t> samples, float v) noexcept {
  const float gain = clampAudioVolume(v);
  if (gain >= 1.0f) {
    return;
  }
  if (gain <= 0.0f) {
    std::fill(samples.begin(), samples.end(), int16_t{0});
    return;
  }
  for (int16_t& s : samples) {
    const long scaled = std::lround(static_cast<double>(s) * static_cast<double>(gain));
    s = static_cast<int16_t>(std::clamp<long>(scaled, -32768L, 32767L));
  }
}

}  // namespace iptv::renderer::internal
