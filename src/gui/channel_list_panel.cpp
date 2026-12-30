#include "iptv/gui/channel_list_panel.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <string_view>
#include <unordered_map>

namespace iptv::gui {

namespace {

constexpr std::string_view kUncategorized = "Uncategorized";

std::string_view normalizeGroup(std::string_view group) noexcept {
  return group.empty() ? kUncategorized : group;
}

bool containsCaseInsensitive(std::string_view haystack, std::string_view needle) {
  if (needle.empty()) {
    return true;
  }
  if (needle.size() > haystack.size()) {
    return false;
  }
  const auto it = std::search(haystack.begin(), haystack.end(), needle.begin(), needle.end(),
                              [](char a, char b) {
                                return std::tolower(static_cast<unsigned char>(a)) ==
                                       std::tolower(static_cast<unsigned char>(b));
                              });
  return it != haystack.end();
}

void drawChannelRowsClipped(ChannelListState& state, const std::vector<size_t>& indices,
                            std::optional<size_t> active_channel, UiCommands& out_commands) {
  static std::optional<size_t> s_last_scrolled_channel;
  if (active_channel.has_value() && active_channel != s_last_scrolled_channel) {
    s_last_scrolled_channel = active_channel;
    for (std::size_t row = 0; row < indices.size(); ++row) {
      if (indices[row] == *active_channel) {
        const float row_h = ImGui::GetTextLineHeightWithSpacing();
        const float view_h = ImGui::GetWindowHeight();
        if (const auto target_y = computeAutoScrollY(row, row_h, view_h, ImGui::GetScrollY())) {
          ImGui::SetScrollY(*target_y);
        }
        break;
      }
    }
  }
  ImGuiListClipper clipper;
  clipper.Begin(static_cast<int>(indices.size()));
  while (clipper.Step()) {
    for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
      const size_t idx = indices[static_cast<size_t>(row)];
      const auto& ch = state.channels[idx];
      ImGui::PushID(static_cast<int>(idx));
      const bool is_fav = state.favorite_urls.contains(ch.url);
      if (ImGui::SmallButton(is_fav ? "*" : "o")) {
        toggleFavoriteUrl(state, ch.url);
      }
      ImGui::SameLine();
      const bool is_selected = active_channel.has_value() && *active_channel == idx;
      const std::string label = ch.name.empty() ? ch.url : ch.name;
      if (ImGui::Selectable(label.c_str(), is_selected)) {
        out_commands.selected_channel = idx;
      }
      ImGui::PopID();
    }
  }
}

void drawGroupsListClipped(ChannelListState& state) {
  const auto groups = extractUniqueGroups(state);
  ImGuiListClipper clipper;
  clipper.Begin(static_cast<int>(groups.size()));
  while (clipper.Step()) {
    for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
      const auto& g = groups[static_cast<size_t>(row)];
      const std::string label = g.name + " (" + std::to_string(g.count) + ")";
      if (ImGui::Selectable(label.c_str(), false)) {
        state.selected_group = g.name;
      }
    }
  }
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

std::vector<GroupSummary> extractUniqueGroups(const ChannelListState& state) {
  std::unordered_map<std::string_view, std::size_t> counts;
  counts.reserve(64);
  for (const auto& ch : state.channels) {
    ++counts[normalizeGroup(ch.group)];
  }
  std::vector<GroupSummary> groups;
  groups.reserve(counts.size());
  for (const auto& [name, count] : counts) {
    groups.push_back(GroupSummary{std::string(name), count});
  }
  std::sort(groups.begin(), groups.end(),
            [](const GroupSummary& a, const GroupSummary& b) { return a.name < b.name; });
  return groups;
}

std::vector<size_t> filterChannelIndicesForTab(const ChannelListState& state,
                                               std::string_view query) {
  std::vector<size_t> result;
  result.reserve(state.channels.size());
  for (size_t i = 0; i < state.channels.size(); ++i) {
    const auto& ch = state.channels[i];
    if (state.active_tab == ChannelTab::Favorites && !state.favorite_urls.contains(ch.url)) {
      continue;
    }
    if (state.active_tab == ChannelTab::Groups && !state.selected_group.empty() &&
        normalizeGroup(ch.group) != state.selected_group) {
      continue;
    }
    if (query.empty() || containsCaseInsensitive(ch.name, query) ||
        containsCaseInsensitive(ch.group, query)) {
      result.push_back(i);
    }
  }
  return result;
}

bool toggleFavoriteUrl(ChannelListState& state, const std::string& url) {
  if (url.empty()) {
    return false;
  }
  if (state.favorite_urls.erase(url) > 0) {
    return false;
  }
  state.favorite_urls.insert(url);
  return true;
}

std::optional<float> computeAutoScrollY(std::size_t active_row, float row_height,
                                        float viewport_height, float current_scroll_y) noexcept {
  if (!std::isfinite(row_height) || !std::isfinite(viewport_height) ||
      !std::isfinite(current_scroll_y) || row_height <= 0.0f || viewport_height <= 0.0f) {
    return std::nullopt;
  }
  const float row_top = static_cast<float>(active_row) * row_height;
  const float row_bottom = row_top + row_height;
  if (row_top >= current_scroll_y && row_bottom <= current_scroll_y + viewport_height) {
    return std::nullopt;
  }
  return std::max(0.0f, row_top - viewport_height * 0.5f + row_height * 0.5f);
}

void drawChannelListPanel(const LayoutRect& bounds, ChannelListState& state,
                          std::optional<size_t> active_channel, std::string& filter_text,
                          UiCommands& out_commands) {
  if (bounds.width <= 0.0f || bounds.height <= 0.0f) {
    return;
  }
  ImGui::SetNextWindowPos(ImVec2(bounds.x, bounds.y), ImGuiCond_Always);
  ImGui::SetNextWindowSize(ImVec2(bounds.width, bounds.height), ImGuiCond_Always);
  constexpr ImGuiWindowFlags kFlags =
      ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse;
  if (ImGui::Begin("Channels", nullptr, kFlags)) {
    if (ImGui::BeginTabBar("##ChannelTabs")) {
      if (ImGui::BeginTabItem("All")) {
        state.active_tab = ChannelTab::All;
        ImGui::EndTabItem();
      }
      if (ImGui::BeginTabItem("Groups")) {
        state.active_tab = ChannelTab::Groups;
        ImGui::EndTabItem();
      }
      if (ImGui::BeginTabItem("Favorites")) {
        state.active_tab = ChannelTab::Favorites;
        ImGui::EndTabItem();
      }
      ImGui::EndTabBar();
    }
    if (state.active_tab == ChannelTab::Groups && state.selected_group.empty()) {
      if (ImGui::BeginChild("##GroupsScrollRegion", ImVec2(0.0f, 0.0f), false)) {
        drawGroupsListClipped(state);
      }
      ImGui::EndChild();
    } else {
      if (state.active_tab == ChannelTab::Groups) {
        if (ImGui::SmallButton("<- Back")) {
          state.selected_group.clear();
        }
        ImGui::SameLine();
        ImGui::TextUnformatted(state.selected_group.c_str());
      }
      std::array<char, 256> buf{};
      const size_t copy_len = std::min(filter_text.size(), buf.size() - 1);
      std::memcpy(buf.data(), filter_text.data(), copy_len);
      if (ImGui::InputTextWithHint("##ChannelSearch", "Search channels...", buf.data(),
                                   buf.size())) {
        filter_text.assign(buf.data());
      }
      if (state.loading) {
        ImGui::TextUnformatted("Loading playlist...");
      }
      const auto indices = filterChannelIndicesForTab(state, filter_text);
      if (ImGui::BeginChild("##ChannelScrollRegion", ImVec2(0.0f, 0.0f), false)) {
        drawChannelRowsClipped(state, indices, active_channel, out_commands);
      }
      ImGui::EndChild();
    }
  }
  ImGui::End();
}

}  // namespace iptv::gui
