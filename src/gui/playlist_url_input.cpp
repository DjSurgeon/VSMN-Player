#include "iptv/gui/playlist_url_input.hpp"

#include <imgui.h>

namespace iptv::gui {

PlaylistUrlValidationResult validatePlaylistUrlInput(std::string_view raw) {
  if (raw.find('\r') != std::string_view::npos || raw.find('\n') != std::string_view::npos) {
    return {false, "", "URL must not contain line breaks"};
  }

  // Trim leading and trailing ' ' and '\t'
  size_t start = 0;
  while (start < raw.size() && (raw[start] == ' ' || raw[start] == '\t'))
    ++start;
  size_t end = raw.size();
  while (end > start && (raw[end - 1] == ' ' || raw[end - 1] == '\t'))
    --end;
  std::string trimmed(raw.begin() + start, raw.begin() + end);

  if (trimmed.empty()) {
    return {false, "", "Playlist URL cannot be empty"};
  }

  std::string_view trimmed_view = trimmed;
  if (!trimmed_view.starts_with("http://") && !trimmed_view.starts_with("https://")) {
    return {false, "", "URL must start with http:// or https://"};
  }

  constexpr size_t http_len = 7;
  constexpr size_t https_len = 8;
  size_t scheme_len = trimmed_view.starts_with("https://") ? https_len : http_len;
  std::string_view after_scheme = trimmed_view.substr(scheme_len);

  const size_t pipe_pos = after_scheme.find('|');
  std::string_view base =
      (pipe_pos == std::string_view::npos) ? after_scheme : after_scheme.substr(0, pipe_pos);

  if (base.empty() || base.front() == '/') {
    return {false, "", "URL must include a valid host"};
  }

  return {true, std::string(trimmed), ""};
}

void renderPlaylistUrlInput(PlaylistUrlInputState& state, UiCommands& out_commands) {
  ImGui::SetNextItemWidth(-64.0f);
  const bool enter_pressed = ImGui::InputTextWithHint(
      "##PlaylistUrl", "https://.../playlist.m3u8", state.url_buffer.data(),
      state.url_buffer.size(), ImGuiInputTextFlags_EnterReturnsTrue);
  ImGui::SameLine();
  const bool load_clicked = ImGui::Button("Load");

  if (enter_pressed || load_clicked) {
    const auto result = validatePlaylistUrlInput(state.url_buffer.data());
    if (result.valid) {
      state.validation_error.clear();
      out_commands.playlist_url = result.normalized_url;
    } else {
      state.validation_error = result.error_message;
    }
  }

  if (!state.validation_error.empty()) {
    ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "%s", state.validation_error.c_str());
  }
}

}  // namespace iptv::gui
