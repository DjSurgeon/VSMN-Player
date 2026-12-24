#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "iptv/gui/player_state.hpp"

namespace iptv::gui {

/** @brief Visual severity classification for audio-video synchronization drift. */
enum class SyncSeverity {
  Ok,        ///< Sync error within +/- 40 ms deadband.
  Warning,   ///< Moderate sync drift (41..120 ms).
  Critical,  ///< Severe sync drift (> 120 ms).
};

/**
 * @brief Classifies audio-video sync error magnitude into a traffic-light severity.
 * @param sync_error_ms Signed sync error in milliseconds.
 * @return Corresponding SyncSeverity level.
 */
[[nodiscard]] SyncSeverity classifySyncSeverity(int64_t sync_error_ms) noexcept;

/**
 * @brief Returns a human-readable badge label for a PlayerStatus value.
 * @param status Current playback lifecycle status.
 * @return Static string view label.
 */
[[nodiscard]] std::string_view playerStatusLabel(PlayerStatus status) noexcept;

/**
 * @brief Formats a byte count into compact human-readable units (B, KB, MB).
 * @param bytes Byte count to format.
 * @return Formatted string.
 */
[[nodiscard]] std::string formatBytesCompact(uint64_t bytes);

/**
 * @brief Formats a bitrate in kbps into compact units (kbps or Mbps).
 * @param kbps Bitrate in kilobits per second.
 * @return Formatted string.
 */
[[nodiscard]] std::string formatBitrateCompact(uint32_t kbps);

/**
 * @brief Formats a compact single-line telemetry summary for the status bar.
 * @param state Immutable per-frame playback telemetry snapshot.
 * @return Single-line telemetry string.
 */
[[nodiscard]] std::string formatTelemetrySummary(const PlayerState& state);

/**
 * @brief Renders the inline live telemetry status bar inside the current ImGui window.
 * @param state Immutable per-frame playback telemetry snapshot.
 */
void renderTelemetryStatusBar(const PlayerState& state);

}  // namespace iptv::gui
