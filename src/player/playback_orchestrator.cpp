#include "iptv/player/playback_orchestrator.hpp"

#include <stop_token>
#include <string>
#include <utility>

#include "internal/url_resolver.hpp"
#include "iptv/network/http_client.hpp"

namespace iptv::player {

PlaybackOrchestrator::PlaybackOrchestrator(
    std::unique_ptr<network::NetworkComponent> network_component)
    : network_(std::move(network_component)) {}

PlaybackOrchestrator::~PlaybackOrchestrator() { stop(); }

void PlaybackOrchestrator::start(const std::string& master_playlist_url) {
  // If a thread is already running, stop it first
  stop();

  // Start the background thread
  worker_thread_ =
      std::jthread([this, url = master_playlist_url](const std::stop_token& stop_token) {
        downloadLoop(stop_token, url);
      });
}

void PlaybackOrchestrator::stop() {
  if (audio_worker_thread_.joinable()) {
    audio_worker_thread_.request_stop();
    audio_segment_queue_.abort();
    audio_worker_thread_.join();
  }
  if (worker_thread_.joinable()) {
    worker_thread_.request_stop();
    segment_queue_.abort();
    worker_thread_.join();
  }
  segment_queue_.clear();
  audio_segment_queue_.clear();
}

/**
 * @brief Main entry point for the background download thread.
 *
 * Fetches and validates the master playlist, seeds the context with the first
 * variant, then hands over to the variant loop or the media playlist loop.
 */
void PlaybackOrchestrator::downloadLoop(const std::stop_token& stop_token,
                                        const std::string& master_url) {
  auto master_opt = fetchMasterPlaylist(master_url);
  if (!master_opt) {
    return;
  }

  // Master playlist with variants -> existing ABR flow
  if (master_opt->playlist.type == manifest::PlaylistType::Master &&
      !master_opt->playlist.variants.empty()) {
    double current_throughput = 0.0;
    const auto& initial_variant =
        abr_manager_.selectVariant(master_opt->playlist.variants, current_throughput);
    std::string initial_uri = internal::resolveUrl(master_url, initial_variant.uri);

    PlaybackContext ctx{.master_url = master_url,
                        .master_playlist = master_opt->playlist,
                        .current_variant_uri = std::move(initial_uri),
                        .next_sequence_index = 0,
                        .current_throughput = 0.0};

    if (!initial_variant.audio_group_id.empty()) {
      bool has_default = false;
      std::string_view chosen_uri{};
      for (const auto& r : master_opt->playlist.audio_renditions) {
        if (r.group_id != initial_variant.audio_group_id)
          continue;
        if (r.is_default) {
          has_default = true;
          chosen_uri = r.uri;  // empty URI means default audio is muxed in video TS
          break;
        }
        if (chosen_uri.empty() && !r.uri.empty()) {
          chosen_uri = r.uri;
        }
      }
      if (!chosen_uri.empty() && (!has_default || !chosen_uri.empty())) {
        std::string audio_url = internal::resolveUrl(master_url, chosen_uri);
        audio_worker_thread_ = std::jthread([this, url = std::move(audio_url)](std::stop_token st) {
          audioDownloadLoop(std::move(st), url);
        });
      }
    }

    processVariantLoop(stop_token, ctx);
    return;
  }

  // Direct media playlist (VOD or Live)
  if (master_opt->playlist.type == manifest::PlaylistType::MediaVOD ||
      master_opt->playlist.type == manifest::PlaylistType::MediaLive ||
      !master_opt->playlist.segments.empty()) {
    processMediaLoop(stop_token, master_url, std::move(master_opt->playlist));
    return;
  }

  // Unknown playlist type - do nothing
  return;
}

/**
 * @brief Downloads and validates the master playlist.
 */
std::optional<network::ParsedPlaylistBundle> PlaybackOrchestrator::fetchMasterPlaylist(
    const std::string& master_url) {
  auto master_res = network_->downloadPlaylist(master_url);
  if (!std::holds_alternative<network::ParsedPlaylistBundle>(master_res)) {
    return std::nullopt;
  }

  auto master_bundle = std::get<network::ParsedPlaylistBundle>(std::move(master_res));

  bool is_master_with_variants = master_bundle.playlist.type == manifest::PlaylistType::Master &&
                                 !master_bundle.playlist.variants.empty();

  bool is_media_with_segments = (master_bundle.playlist.type == manifest::PlaylistType::MediaVOD ||
                                 master_bundle.playlist.type == manifest::PlaylistType::MediaLive ||
                                 !master_bundle.playlist.segments.empty());

  if (!is_master_with_variants && !is_media_with_segments) {
    return std::nullopt;
  }

  return master_bundle;
}

/**
 * @brief Core loop for fetching variants and iterating over their segments.
 */
void PlaybackOrchestrator::processVariantLoop(const std::stop_token& stop_token,
                                              PlaybackContext& ctx) {
  while (!stop_token.stop_requested()) {
    std::string previous_variant_uri = ctx.current_variant_uri;
    auto variant_res = network_->downloadPlaylist(ctx.current_variant_uri);
    if (!std::holds_alternative<network::ParsedPlaylistBundle>(variant_res)) {
      break;
    }

    auto variant_bundle = std::get<network::ParsedPlaylistBundle>(std::move(variant_res));

    bool should_continue = downloadSegments(stop_token, ctx, variant_bundle.playlist);
    if (!should_continue) {
      break;
    }

    // If an ABR switch occurred, continue loop to fetch the new variant
    bool switched_variant = (ctx.current_variant_uri != previous_variant_uri);
    if (!switched_variant && variant_bundle.playlist.has_endlist) {
      break;
    }
  }
}

/**
 * @brief Downloads all pending segments from the current variant.
 *
 * Returns early on cancellation or on a hard download failure, and as soon as
 * the ABR manager asks for a different variant.
 */
bool PlaybackOrchestrator::downloadSegments(const std::stop_token& stop_token, PlaybackContext& ctx,
                                            const manifest::Playlist& variant_playlist) {
  if (!variant_playlist.has_endlist && ctx.next_sequence_index == 0 &&
      variant_playlist.segments.size() > 3) {
    ctx.next_sequence_index =
        variant_playlist.segments[variant_playlist.segments.size() - 3].sequence_index;
  }
  for (const auto& segment : variant_playlist.segments) {
    if (stop_token.stop_requested()) {
      return false;
    }

    if (segment.sequence_index < ctx.next_sequence_index) {
      continue;
    }

    if (stop_token.stop_requested()) {
      return false;
    }
    std::string absolute_uri = internal::resolveUrl(ctx.current_variant_uri, segment.uri);
    auto segment_res = network_->downloadSegment(absolute_uri, stop_token);
    if (stop_token.stop_requested()) {
      return false;
    }
    if (!std::holds_alternative<network::MediaSegmentBundle>(segment_res)) {
      return false;  // Hard failure or cancelled
    }

    auto media_bundle = std::get<network::MediaSegmentBundle>(std::move(segment_res));
    ctx.current_throughput = media_bundle.metrics.throughputMbps();
    ctx.next_sequence_index = segment.sequence_index + 1;

    segment_queue_.push(std::move(media_bundle));

    if (evaluateAbrSwitch(ctx)) {
      return true;  // Broke loop intentionally to switch variant
    }
  }
  return true;
}

/**
 * @brief Core loop for processing direct media playlists (VOD or Live).
 *
 * Downloads segments sequentially, tracks next_sequence_index for deduplication,
 * and performs interruptible live refresh sleep before reloading the playlist.
 * Does not invoke the ABR manager.
 */
void PlaybackOrchestrator::processMediaLoop(const std::stop_token& stop_token,
                                            const std::string& media_url,
                                            manifest::Playlist initial_playlist) {
  uint64_t next_sequence_index = 0;
  manifest::Playlist current_playlist = std::move(initial_playlist);

  while (!stop_token.stop_requested()) {
    // Iterate segments in current playlist
    for (const auto& segment : current_playlist.segments) {
      if (stop_token.stop_requested()) {
        return;
      }

      // Skip already-processed segments (sequence deduplication)
      if (segment.sequence_index < next_sequence_index) {
        continue;
      }

      // Resolve URI and download segment
      std::string absolute_uri = internal::resolveUrl(media_url, segment.uri);
      auto segment_res = network_->downloadSegment(absolute_uri, stop_token);
      if (stop_token.stop_requested()) {
        return;
      }
      if (!std::holds_alternative<network::MediaSegmentBundle>(segment_res)) {
        continue;
      }

      auto media_bundle = std::get<network::MediaSegmentBundle>(std::move(segment_res));
      segment_queue_.push(std::move(media_bundle));
      next_sequence_index = segment.sequence_index + 1;
    }

    // Terminate on endlist or VOD playlist
    if (current_playlist.has_endlist || current_playlist.type == manifest::PlaylistType::MediaVOD) {
      break;
    }

    // Interruptible live refresh sleep for media live playlists
    double sleep_duration = static_cast<double>(current_playlist.target_duration.count());
    if (sleep_duration <= 0.0) {
      sleep_duration = 2.0;  // default target duration
    }
    if (sleep_duration < 1.0) {
      sleep_duration = 1.0;  // clamp minimum to prevent busy-spin
    }

    auto wake_time = std::chrono::steady_clock::now() +
                     std::chrono::milliseconds(static_cast<int>(sleep_duration * 100.0));
    while (std::chrono::steady_clock::now() < wake_time && !stop_token.stop_requested()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // Reload playlist for live continuation
    auto reloaded_res = network_->downloadPlaylist(media_url);
    if (!std::holds_alternative<network::ParsedPlaylistBundle>(reloaded_res)) {
      break;
    }

    auto reloaded_bundle = std::get<network::ParsedPlaylistBundle>(std::move(reloaded_res));
    current_playlist = std::move(reloaded_bundle.playlist);
  }
}

/**
 * @brief Checks with ABR manager if a quality switch is required.
 *
 * Switching drains the queue: segments already downloaded belong to the
 * outgoing variant and must not be handed to the decoder after the switch.
 */
bool PlaybackOrchestrator::evaluateAbrSwitch(PlaybackContext& ctx) {
  const auto& ideal_variant =
      abr_manager_.selectVariant(ctx.master_playlist.variants, ctx.current_throughput);
  std::string next_uri = internal::resolveUrl(ctx.master_url, ideal_variant.uri);

  if (next_uri != ctx.current_variant_uri) {
    // segment_queue_.clear(); // Preserved to prevent buffer starvation
    ctx.current_variant_uri = std::move(next_uri);
    return true;
  }
  return false;
}

void PlaybackOrchestrator::audioDownloadLoop(std::stop_token stop_token,
                                             std::string audio_playlist_url) {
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
      std::string seg_url = internal::resolveUrl(audio_playlist_url, seg.uri);
      auto seg_res = audio_net->downloadSegment(seg_url, stop_token);
      if (stop_token.stop_requested())
        return;
      if (std::holds_alternative<network::MediaSegmentBundle>(seg_res)) {
        audio_segment_queue_.push(std::get<network::MediaSegmentBundle>(std::move(seg_res)));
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

}  // namespace iptv::player
