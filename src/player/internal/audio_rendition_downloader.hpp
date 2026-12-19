#pragma once

#include <stop_token>
#include <string>

#include "iptv/concurrency/concurrent_queue.hpp"
#include "iptv/network/network_component.hpp"

namespace iptv::player::internal {

/**
 * @brief Runs a dedicated HTTP download loop for a separate HLS audio rendition playlist.
 * @param stop_token Cooperative cancellation token.
 * @param audio_playlist_url Resolved URL of the audio media playlist.
 * @param output_queue Bounded queue receiving downloaded audio media segment bundles.
 */
void runAudioRenditionDownloadLoop(
    std::stop_token stop_token, std::string audio_playlist_url,
    iptv::ConcurrentQueue<network::MediaSegmentBundle>& output_queue);

}  // namespace iptv::player::internal
