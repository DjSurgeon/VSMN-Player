#include "iptv/gui/channel_switch_controller.hpp"

#include <utility>

namespace iptv {
namespace gui {

ChannelSwitchResult ChannelSwitchController::requestSwitch(size_t channel_index,
                                                           const ChannelListState& list,
                                                           PlayerState& state) {
  if (channel_index >= list.channels.size() || list.channels[channel_index].url.empty()) {
    return {false, currentGeneration(), ""};
  }
  if (state.current_channel_index.has_value() && *state.current_channel_index == channel_index &&
      (state.status == PlayerStatus::Playing || state.status == PlayerStatus::Loading)) {
    return {false, currentGeneration(), ""};
  }
  const uint64_t next_gen = generation_.fetch_add(1, std::memory_order_acq_rel) + 1;
  state.current_channel_index = channel_index;
  state.status = PlayerStatus::Loading;
  state.last_error.reset();
  return {true, next_gen, list.channels[channel_index].url};
}

bool ChannelSwitchController::isCurrentGeneration(uint64_t generation) const noexcept {
  return generation == generation_.load(std::memory_order_acquire);
}

bool ChannelSwitchController::markPlaying(uint64_t generation, PlayerState& state) noexcept {
  if (!isCurrentGeneration(generation)) {
    return false;
  }
  state.status = PlayerStatus::Playing;
  state.last_error.reset();
  return true;
}

bool ChannelSwitchController::markError(uint64_t generation, std::string error,
                                        PlayerState& state) {
  if (!isCurrentGeneration(generation)) {
    return false;
  }
  state.status = PlayerStatus::Error;
  state.last_error = std::move(error);
  return true;
}

void ChannelSwitchController::requestStop(PlayerState& state) noexcept {
  generation_.fetch_add(1, std::memory_order_acq_rel);
  state.status = PlayerStatus::Stopped;
}

uint64_t ChannelSwitchController::currentGeneration() const noexcept {
  return generation_.load(std::memory_order_acquire);
}

}  // namespace gui
}  // namespace iptv
