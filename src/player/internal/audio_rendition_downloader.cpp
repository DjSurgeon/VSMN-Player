#include "internal/audio_rendition_downloader.hpp"

#include <chrono>
#include <cstdint>
#include <memory>
#include <thread>
#include <variant>

#include "internal/url_resolver.hpp"
#include "iptv/network/http_client.hpp"
#include "iptv/network/http_network_config.hpp"

namespace iptv::player::internal {

void runAudioRenditionDownloadLoop(
    std::stop_token stop_token, std::string audio_playlist_url,
    iptv::ConcurrentQueue<network::MediaSegmentBundle>& output_queue) {
  auto audio_http = std::make_unique<network::HttpClient>();
  network::NetworkConfig audio_cfg{};
  audio_cfg.timeout = std::chrono::seconds(15);
  audio_cfg.ssl_verify = false;
  audio_http->setNetworkConfig(audio_cfg);
  auto audio_net = std::make_unique<network::NetworkComponent>(std::move(audio_http));
  uint64_t next_seq = 0;
  while (!stop_token.stop_requested()) {
    auto res = audio_net->downloadPlaylist(audio_playlist_url);
    if (!std::holds_alternative<network::ParsedPlaylistBundle>(res)) {
      break;
    }
    auto bundle = std::get<network::ParsedPlaylistBundle>(std::move(res));
    bool downloaded_any = false;
    if (!bundle.playlist.has_endlist && next_seq == 0 && bundle.playlist.segments.size() > 3) {
      next_seq = bundle.playlist.segments[bundle.playlist.segments.size() - 3].sequence_index;
    }
    for (const auto& seg : bundle.playlist.segments) {
      if (stop_token.stop_requested())
        return;
      if (seg.sequence_index < next_seq)
        continue;
      std::string seg_url = resolveUrl(audio_playlist_url, seg.uri);
      auto seg_res = audio_net->downloadSegment(seg_url, stop_token);
      if (stop_token.stop_requested())
        return;
      if (std::holds_alternative<network::MediaSegmentBundle>(seg_res)) {
        output_queue.push(std::get<network::MediaSegmentBundle>(std::move(seg_res)));
        next_seq = seg.sequence_index + 1;
        downloaded_any = true;
      }
    }
    if (bundle.playlist.has_endlist)
      break;
    int sleep_ms = downloaded_any ? 500 : 1000;
    for (int i = 0; i < sleep_ms / 50 && !stop_token.stop_requested(); ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
  }
}

}  // namespace iptv::player::internal
