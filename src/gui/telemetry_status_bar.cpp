#include "iptv/gui/telemetry_status_bar.hpp"

#include <imgui.h>

#include <cstdio>

namespace iptv::gui {

SyncSeverity classifySyncSeverity(int64_t sync_error_ms) noexcept {
  const uint64_t abs_err = (sync_error_ms < 0) ? static_cast<uint64_t>(-(sync_error_ms + 1)) + 1ULL
                                               : static_cast<uint64_t>(sync_error_ms);
  if (abs_err <= 40ULL) {
    return SyncSeverity::Ok;
  }
  if (abs_err <= 120ULL) {
    return SyncSeverity::Warning;
  }
  return SyncSeverity::Critical;
}

std::string_view playerStatusLabel(PlayerStatus status) noexcept {
  switch (status) {
    case PlayerStatus::Idle:
      return "Idle";
    case PlayerStatus::Loading:
      return "Loading";
    case PlayerStatus::Playing:
      return "Playing";
    case PlayerStatus::Paused:
      return "Paused";
    case PlayerStatus::Stopped:
      return "Stopped";
    case PlayerStatus::Error:
      return "Error";
  }
  return "Idle";
}

std::string formatBytesCompact(uint64_t bytes) {
  char buf[32];
  if (bytes < 1024ULL) {
    std::snprintf(buf, sizeof(buf), "%llu B", static_cast<unsigned long long>(bytes));
  } else if (bytes < 1024ULL * 1024ULL) {
    std::snprintf(buf, sizeof(buf), "%.1f KB", static_cast<double>(bytes) / 1024.0);
  } else {
    std::snprintf(buf, sizeof(buf), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
  }
  return std::string(buf);
}

std::string formatBitrateCompact(uint32_t kbps) {
  char buf[32];
  if (kbps < 1000U) {
    std::snprintf(buf, sizeof(buf), "%u kbps", kbps);
  } else {
    std::snprintf(buf, sizeof(buf), "%.1f Mbps", static_cast<double>(kbps) / 1000.0);
  }
  return std::string(buf);
}

std::string formatTelemetrySummary(const PlayerState& state) {
  const std::string drop_str = formatBytesCompact(state.dropped_bytes);
  const std::string br_str = formatBitrateCompact(state.bitrate_kbps);
  const char* vcodec = state.active_video_codec.empty() ? "--" : state.active_video_codec.c_str();
  const char* acodec = state.active_audio_codec.empty() ? "--" : state.active_audio_codec.c_str();
  char buf[256];
  std::snprintf(buf, sizeof(buf),
                "FPS: %.1f | Sync: %+lldms | Underruns: %llu | Drop: %s | %s | %s/%s", state.fps,
                static_cast<long long>(state.sync_error_ms),
                static_cast<unsigned long long>(state.underruns), drop_str.c_str(), br_str.c_str(),
                vcodec, acodec);
  return std::string(buf);
}

void renderTelemetryStatusBar(const PlayerState& state) {
  const std::string_view label = playerStatusLabel(state.status);
  ImGui::Text("[%.*s]", static_cast<int>(label.size()), label.data());
  ImGui::SameLine();

  ImVec4 color(0.3f, 0.9f, 0.4f, 1.0f);
  switch (classifySyncSeverity(state.sync_error_ms)) {
    case SyncSeverity::Ok:
      color = ImVec4(0.3f, 0.9f, 0.4f, 1.0f);
      break;
    case SyncSeverity::Warning:
      color = ImVec4(1.0f, 0.85f, 0.25f, 1.0f);
      break;
    case SyncSeverity::Critical:
      color = ImVec4(1.0f, 0.35f, 0.35f, 1.0f);
      break;
  }

  const std::string summary = formatTelemetrySummary(state);
  ImGui::TextColored(color, "%s", summary.c_str());
}

}  // namespace iptv::gui
