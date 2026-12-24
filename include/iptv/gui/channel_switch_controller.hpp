#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>

#include "iptv/gui/channel_list_state.hpp"
#include "iptv/gui/player_state.hpp"

namespace iptv {
namespace gui {

/** @brief Result of a channel switch operation. */
struct ChannelSwitchResult {
  bool switched{false};
  uint64_t generation{0};
  std::string target_url;
};

class ChannelSwitchController {
 public:
  /** @brief Requests a switch to the specified channel index.
   *  @param channel_index The zero-based index of the target channel.
   *  @param list The channel list state.
   *  @param state The player state.
   *  @return Result of the switch request, including success flag, generation, and target URL.
   */
  [[nodiscard]] ChannelSwitchResult requestSwitch(size_t channel_index,
                                                  const ChannelListState& list, PlayerState& state);

  /** @brief Checks if the provided generation matches the current controller generation.
   *  @param generation The generation to compare against.
   *  @return True if the generation is current, false otherwise.
   */
  [[nodiscard]] bool isCurrentGeneration(uint64_t generation) const noexcept;

  /** @brief Marks the current session as playing for the given generation.
   *  @param generation The generation to validate against.
   *  @param state The player state to update.
   *  @return True if the state was successfully marked as playing, false if generation mismatch.
   */
  bool markPlaying(uint64_t generation, PlayerState& state) noexcept;

  /** @brief Marks the current session as errored with the given error message for the given
   * generation.
   *  @param generation The generation to validate against.
   *  @param error The error message to store.
   *  @param state The player state to update.
   *  @return True if the state was successfully marked as errored, false if generation mismatch.
   */
  bool markError(uint64_t generation, std::string error, PlayerState& state);

  /** @brief Requests to stop the current playback/operation.
   *  @param state The player state to update.
   */
  void requestStop(PlayerState& state) noexcept;

  /** @brief Returns the current generation value.
   *  @return The current generation count.
   */
  [[nodiscard]] uint64_t currentGeneration() const noexcept;

 private:
  std::atomic<uint64_t> generation_{0};
};

}  // namespace gui
}  // namespace iptv
