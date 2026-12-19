#pragma once

#include <atomic>
#include <memory>
#include <stop_token>
#include <string>

#include "iptv/concurrency/concurrent_queue.hpp"
#include "iptv/decoder/ffmpeg_audio_decoder.hpp"
#include "iptv/decoder/ffmpeg_decoder.hpp"
#include "iptv/demux/ts_demuxer.hpp"
#include "iptv/network/network_component.hpp"
#include "iptv/renderer/sdl_audio_renderer.hpp"

namespace iptv::player::internal {

/** @brief Non-owning references required by the primary MPEG-TS demux worker loop. */
struct PrimaryDemuxContext {
  iptv::ConcurrentQueue<network::MediaSegmentBundle>& segment_queue;
  demux::TsDemuxer& demuxer;
  std::unique_ptr<decoder::FFmpegAudioDecoder>& audio_decoder;
  std::unique_ptr<decoder::FFmpegDecoder>& video_decoder;
  std::string& current_audio_codec;
  std::string& current_video_codec;
  renderer::SdlAudioRenderer* audio_renderer;
  iptv::ConcurrentQueue<demux::DemuxedPacket>& video_packet_queue;
  std::atomic<bool>& stop_flag;
};

/** @brief Demuxes primary segments, decodes muxed audio, and queues video packets. */
void runPrimaryDemuxLoop(std::stop_token st, PrimaryDemuxContext ctx);

/** @brief Demuxes and decodes separate HLS audio rendition segments. */
void runSeparateAudioDemuxLoop(std::stop_token st,
                               iptv::ConcurrentQueue<network::MediaSegmentBundle>& audio_queue,
                               renderer::SdlAudioRenderer* audio_renderer,
                               std::atomic<bool>& stop_flag);

}  // namespace iptv::player::internal
