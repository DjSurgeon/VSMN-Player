#include "iptv/gui/channel_list_panel.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <string_view>

namespace iptv::gui {

namespace {

bool containsCaseInsensitive(std::string_view haystack, std::string_view needle) noexcept {
  if (needle.empty()) {
    return true;
  }
  auto it = std::search(haystack.begin(), haystack.end(), needle.begin(), needle.end(),
                        [](char a, char b) {
                          return std::tolower(static_cast<unsigned char>(a)) ==
                                 std::tolower(static_cast<unsigned char>(b));
                        });
  return it != haystack.end();
}

}  // namespace

std::vector<size_t> filterChannelIndices(const ChannelListState& state) {
  std::vector<size_t> result;
  result.reserve(state.channels.size());
  for (size_t i = 0; i < state.channels.size(); ++i) {
    const auto& ch = state.channels[i];
    if (containsCaseInsensitive(ch.name, state.filter) ||
        containsCaseInsensitive(ch.group, state.filter)) {
      result.push_back(i);
    }
  }
  return result;
}

void drawChannelListPanel(const LayoutRect& bounds, const ChannelListState& state,
                          std::optional<size_t> active_channel, std::string& filter_text,
                          UiCommands& out_commands) {
  if (bounds.width <= 0.0f || bounds.height <= 0.0f) {
    return;
  }

  ImGui::SetNextWindowPos(ImVec2(bounds.x, bounds.y), ImGuiCond_Always);
  ImGui::SetNextWindowSize(ImVec2(bounds.width, bounds.height), ImGuiCond_Always);
  constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                      ImGuiWindowFlags_NoCollapse |
                                      ImGuiWindowFlags_NoSavedSettings;

  if (!ImGui::Begin("Channels", nullptr, kFlags)) {
    ImGui::End();
    return;
  }

  std::array<char, 256> buf{};
  const size_t copy_len = std::min(filter_text.size(), buf.size() - 1);
  std::memcpy(buf.data(), filter_text.data(), copy_len);
  ImGui::SetNextItemWidth(-1.0f);
  if (ImGui::InputTextWithHint("##channel_filter", "Search channels...", buf.data(), buf.size())) {
    filter_text.assign(buf.data());
  }

  const auto indices = filterChannelIndices(state);
  ImGui::TextDisabled("%zu / %zu channels", indices.size(), state.channels.size());
  ImGui::Separator();

  if (state.loading) {
    ImGui::TextUnformatted("Loading playlist...");
  } else if (state.channels.empty()) {
    ImGui::TextDisabled("No channels loaded.");
  } else if (indices.empty()) {
    ImGui::TextDisabled("No matching channels.");
  } else if (ImGui::BeginChild("##channel_scroll", ImVec2(0.0f, 0.0f), false)) {
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(indices.size()));
    while (clipper.Step()) {
      for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
        const size_t orig_idx = indices[static_cast<size_t>(row)];
        const bool is_selected = active_channel.has_value() && *active_channel == orig_idx;
        ImGui::PushID(static_cast<int>(orig_idx));
        if (ImGui::Selectable(state.channels[orig_idx].name.c_str(), is_selected)) {
          out_commands.selected_channel = orig_idx;
        }
        ImGui::PopID();
      }
    }
    ImGui::EndChild();
  }

  ImGui::End();
}

}  // namespace iptv::gui
