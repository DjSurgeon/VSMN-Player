#pragma once

#include <array>
#include <string>
#include <string_view>

#include "iptv/gui/ui_commands.hpp"

namespace iptv::gui {

/** @brief Result of validating a playlist URL input. */
struct PlaylistUrlValidationResult {
  ///< Whether the URL is valid.
  bool valid{false};
  ///< The normalized URL.
  std::string normalized_url;
  ///< The error message when the URL is invalid.
  std::string error_message;
};

/** @brief State for the playlist URL input widget. */
struct PlaylistUrlInputState {
  ///< Buffer for the playlist URL input.
  std::array<char, 2048> url_buffer{};
  ///< Validation error message.
  std::string validation_error;
};

/** @brief Validates a playlist URL input.
 * @param raw The raw URL input.
 * @return A PlaylistUrlValidationResult.
 */
[[nodiscard]] PlaylistUrlValidationResult validatePlaylistUrlInput(std::string_view raw);

/** @brief Renders the playlist URL input.
 * @param state The input state.
 * @param out_commands The UI commands to emit.
 */
void renderPlaylistUrlInput(PlaylistUrlInputState& state, UiCommands& out_commands);

}  // namespace iptv::gui
