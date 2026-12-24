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

}  // namespace iptv::gui::test
