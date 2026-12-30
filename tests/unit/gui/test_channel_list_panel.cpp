#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "iptv/gui/channel_list_panel.hpp"

namespace iptv::gui::test {

TEST(ChannelListPanelTest, EmptyFilterReturnsAllChannelIndicesInOrder) {
  ChannelListState state;
  state.channels = {
      {"La 1", "https://example.com/la1.m3u8", "Spain"},
      {"Rai 1", "https://example.com/rai1.m3u8", "Italy"},
      {"TV3", "https://example.com/tv3.m3u8", "Catalonia"},
  };
  const auto indices = filterChannelIndices(state);
  ASSERT_EQ(indices.size(), 3u);
  EXPECT_EQ(indices[0], 0u);
  EXPECT_EQ(indices[1], 1u);
  EXPECT_EQ(indices[2], 2u);
}

TEST(ChannelListPanelTest, FilterMatchesNameAndGroupCaseInsensitively) {
  ChannelListState state;
  state.channels = {
      {"RTVE La 1", "https://example.com/la1.m3u8", "Spain"},
      {"Rai 1 HD", "https://example.com/rai1.m3u8", "Italy"},
      {"Fox News", "https://example.com/fox.m3u8", "USA"},
  };

  state.filter = "rai";
  auto by_name = filterChannelIndices(state);
  ASSERT_EQ(by_name.size(), 1u);
  EXPECT_EQ(by_name[0], 1u);

  state.filter = "SPAIN";
  auto by_group = filterChannelIndices(state);
  ASSERT_EQ(by_group.size(), 1u);
  EXPECT_EQ(by_group[0], 0u);
}

TEST(ChannelListPanelTest, FilterNoMatchReturnsEmptyVector) {
  ChannelListState state;
  state.channels = {{"La 1", "https://example.com/la1.m3u8", "Spain"}};
  state.filter = "nonexistent_channel_xyz";
  EXPECT_TRUE(filterChannelIndices(state).empty());
}

TEST(ChannelListPanelTest, BenchmarkFilter5000ChannelsUnderBudget) {
  ChannelListState state;
  state.channels.reserve(5000);
  for (size_t i = 0; i < 5000; ++i) {
    state.channels.push_back(
        {"Channel " + std::to_string(i), "https://example.com/" + std::to_string(i), "Sports"});
  }
  state.filter = "4999";

  const auto start = std::chrono::steady_clock::now();
  const auto indices = filterChannelIndices(state);
  const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::steady_clock::now() - start)
                              .count();

  ASSERT_EQ(indices.size(), 1u);
  EXPECT_EQ(indices[0], 4999u);
  EXPECT_LT(elapsed_ms, 10) << "Filtering 5000 channels took " << elapsed_ms << " ms";
}

TEST(ChannelListPanelTest, ExtractUniqueGroupsSortsAndCountsCorrectly) {
  ChannelListState state;
  state.channels = {
      {"La 1", "https://ex.com/1", "Spain"},
      {"La 2", "https://ex.com/2", "Spain"},
      {"BBC", "https://ex.com/3", "News"},
      {"Unknown", "https://ex.com/4", ""},
  };
  const auto groups = extractUniqueGroups(state);
  ASSERT_EQ(groups.size(), 3u);
  EXPECT_EQ(groups[0].name, "News");
  EXPECT_EQ(groups[0].count, 1u);
  EXPECT_EQ(groups[1].name, "Spain");
  EXPECT_EQ(groups[1].count, 2u);
  EXPECT_EQ(groups[2].name, "Uncategorized");
  EXPECT_EQ(groups[2].count, 1u);
}

TEST(ChannelListPanelTest, FilterForTabSupportsGroupsAndFavorites) {
  ChannelListState state;
  state.channels = {
      {"La 1", "https://ex.com/1", "Spain"},
      {"La 2", "https://ex.com/2", "Spain"},
      {"BBC", "https://ex.com/3", "News"},
  };

  state.active_tab = ChannelTab::Groups;
  state.selected_group = "Spain";
  const auto spain = filterChannelIndicesForTab(state, "");
  ASSERT_EQ(spain.size(), 2u);
  EXPECT_EQ(spain[0], 0u);
  EXPECT_EQ(spain[1], 1u);

  EXPECT_TRUE(toggleFavoriteUrl(state, "https://ex.com/3"));
  state.active_tab = ChannelTab::Favorites;
  const auto favs = filterChannelIndicesForTab(state, "bbc");
  ASSERT_EQ(favs.size(), 1u);
  EXPECT_EQ(favs[0], 2u);

  EXPECT_FALSE(toggleFavoriteUrl(state, "https://ex.com/3"));
  EXPECT_TRUE(filterChannelIndicesForTab(state, "").empty());
}

TEST(ChannelListPanelTest, Benchmark5000ChannelsGroupAndTabFilterUnderBudget) {
  ChannelListState state;
  state.channels.reserve(5000);
  for (size_t i = 0; i < 5000; ++i) {
    state.channels.push_back({"Ch " + std::to_string(i), "https://ex.com/" + std::to_string(i),
                              "Group_" + std::to_string(i % 20)});
  }
  state.active_tab = ChannelTab::Groups;
  state.selected_group = "Group_7";

  const auto start = std::chrono::steady_clock::now();
  const auto groups = extractUniqueGroups(state);
  const auto filtered = filterChannelIndicesForTab(state, "");
  const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::steady_clock::now() - start)
                              .count();

  EXPECT_EQ(groups.size(), 20u);
  EXPECT_EQ(filtered.size(), 250u);
  EXPECT_LT(elapsed_ms, 50) << "Group + tab filter on 5000 channels took " << elapsed_ms << " ms";
}

TEST(ChannelListPanelTest, ComputeAutoScrollYReturnsNulloptWhenVisibleAndCentersWhenOffscreen) {
  EXPECT_EQ(computeAutoScrollY(5, 20.0f, 200.0f, 50.0f), std::nullopt);
  const auto below = computeAutoScrollY(20, 20.0f, 200.0f, 0.0f);
  ASSERT_TRUE(below.has_value());
  EXPECT_FLOAT_EQ(*below, 310.0f);
  const auto above = computeAutoScrollY(1, 20.0f, 200.0f, 300.0f);
  ASSERT_TRUE(above.has_value());
  EXPECT_FLOAT_EQ(*above, 0.0f);
  EXPECT_EQ(computeAutoScrollY(5, 0.0f, 200.0f, 0.0f), std::nullopt);
  EXPECT_EQ(computeAutoScrollY(5, 20.0f, -10.0f, 0.0f), std::nullopt);
}
}  // namespace iptv::gui::test
