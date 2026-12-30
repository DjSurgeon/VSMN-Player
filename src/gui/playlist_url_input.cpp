#include "iptv/gui/playlist_url_input.hpp"

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace iptv::gui {

namespace {

std::string_view trimSpaces(std::string_view s) noexcept {
  constexpr std::string_view kWs = " \t";
  const std::size_t b = s.find_first_not_of(kWs);
  if (b == std::string_view::npos) {
    return {};
  }
  const std::size_t e = s.find_last_not_of(kWs);
  return s.substr(b, e - b + 1);
}

bool hasM3uExtension(std::string_view path) noexcept {
  const std::size_t dot = path.rfind('.');
  if (dot == std::string_view::npos) {
    return false;
  }
  std::string ext(path.substr(dot));
  std::transform(ext.begin(), ext.end(), ext.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return ext == ".m3u" || ext == ".m3u8";
}

}  // namespace

PlaylistUrlValidationResult validatePlaylistUrlInput(std::string_view raw) {
  if (raw.find('\r') != std::string_view::npos || raw.find('\n') != std::string_view::npos) {
    return {false, {}, "URL must not contain newline characters"};
  }
  const std::string_view trimmed = trimSpaces(raw);
  if (trimmed.empty()) {
    return {false, {}, "Playlist URL or file path cannot be empty"};
  }
  if (trimmed.starts_with("http://") || trimmed.starts_with("https://")) {
    const std::size_t scheme_len = trimmed.starts_with("https://") ? 8u : 7u;
    const std::size_t pipe_pos = trimmed.find('|');
    const std::string_view base =
        (pipe_pos == std::string_view::npos) ? trimmed : trimmed.substr(0, pipe_pos);
    const std::string_view rest = base.substr(scheme_len);
    const std::size_t slash_pos = rest.find('/');
    const std::string_view host =
        (slash_pos == std::string_view::npos) ? rest : rest.substr(0, slash_pos);
    if (host.empty()) {
      return {false, {}, "URL must include a non-empty host"};
    }
    return {true, std::string(trimmed), {}};
  }
  if (trimmed.find("://") != std::string_view::npos) {
    return {false, {}, "URL must start with http:// or https://"};
  }
  if (hasM3uExtension(trimmed)) {
    std::error_code ec;
    const std::filesystem::path p(trimmed);
    if (!std::filesystem::is_regular_file(p, ec)) {
      return {false, {}, "Local playlist file not found"};
    }
    std::ifstream probe(p, std::ios::binary);
    if (!probe) {
      return {false, {}, "Local playlist file is not readable"};
    }
    return {true, std::string(trimmed), {}};
  }
  return {false, {}, "Enter an http(s):// URL or a local .m3u/.m3u8 file path"};
}

void renderPlaylistUrlInput(PlaylistUrlInputState& state, UiCommands& out_commands) {
  ImGui::SetNextItemWidth(-120.0f);
  const bool submitted = ImGui::InputTextWithHint(
      "##PlaylistUrl", "http(s)://... or /path/list.m3u", state.url_buffer.data(),
      state.url_buffer.size(), ImGuiInputTextFlags_EnterReturnsTrue);
  ImGui::SameLine();
  const bool load_clicked = ImGui::Button("Load");
  ImGui::SameLine();
  const bool refresh_clicked = ImGui::Button("Refresh");

  if (submitted || load_clicked || refresh_clicked) {
    const auto res = validatePlaylistUrlInput(state.url_buffer.data());
    if (res.valid) {
      state.validation_error.clear();
      out_commands.playlist_url = res.normalized_url;
    } else {
      state.validation_error = res.error_message;
    }
  }
  if (!state.validation_error.empty()) {
    ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "%s", state.validation_error.c_str());
  }
}

}  // namespace iptv::gui
