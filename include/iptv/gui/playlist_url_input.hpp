#pragma once
#include <array>
#include <string>
#include <string_view>

#include "iptv/gui/ui_commands.hpp"

namespace iptv::gui {

struct PlaylistUrlValidationResult {
  bool valid{false};
  std::string normalized_url;
  std::string error_message;
};

struct PlaylistUrlInputState {
  std::array<char, 2048> url_buffer{};
  std::string validation_error;
};

[[nodiscard]] PlaylistUrlValidationResult validatePlaylistUrlInput(std::string_view raw);
void renderPlaylistUrlInput(PlaylistUrlInputState& state, UiCommands& out_commands);

}  // namespace iptv::gui
