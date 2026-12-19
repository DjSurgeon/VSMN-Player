#include "internal/pipeline_demux_workers.hpp"

#include <cstring>
#include <exception>
#include <span>
#include <thread>

namespace iptv::player::internal {

void runPrimaryDemuxLoop(std::stop_token st, PrimaryDemuxContext ctx) {
  while (!st.stop_requested() && !ctx.stop_flag.load(std::memory_order_acquire)) {
    auto bundle = ctx.segment_queue.pop(st);
    if (!bundle.has_value()) {
      if (st.stop_requested())
        break;
      std::this_thread::yield();
      continue;
    }
    demux::DemuxResult res;
    try {
      res = ctx.demuxer.demuxExtended(std::span<const uint8_t>(bundle->raw_buffer));
    } catch (const std::exception&) {
      continue;
    }

    if (res.audio_codec.empty() || std::strcmp(res.audio_codec.c_str(), "none") == 0) {
      if (!ctx.audio_decoder) {
        ctx.audio_decoder = std::make_unique<decoder::FFmpegAudioDecoder>("aac");
        ctx.current_audio_codec = "aac";
      }
    } else if (res.audio_codec != ctx.current_audio_codec) {
      ctx.audio_decoder = std::make_unique<decoder::FFmpegAudioDecoder>(res.audio_codec);
      ctx.current_audio_codec = res.audio_codec;
    }

    if (res.video_codec.empty() || std::strcmp(res.video_codec.c_str(), "none") == 0) {
      if (!ctx.video_decoder) {
        ctx.video_decoder = std::make_unique<decoder::FFmpegDecoder>("h264");
        ctx.current_video_codec = "h264";
      }
    } else if (res.video_codec != ctx.current_video_codec) {
      ctx.video_decoder = std::make_unique<decoder::FFmpegDecoder>(res.video_codec);
      ctx.current_video_codec = res.video_codec;
    }

    for (auto& pkt : res.packets) {
      if (ctx.stop_flag.load(std::memory_order_acquire))
        break;
      if (pkt.stream_index == res.audio_stream_index && res.audio_stream_index >= 0) {
        try {
          auto frames =
              ctx.audio_decoder->decode(std::span<const uint8_t>(pkt.data), pkt.pts, pkt.dts);
          for (auto& f : frames)
            if (ctx.audio_renderer)
              ctx.audio_renderer->render(std::move(f));
        } catch (...) {
          continue;
        }
      } else if (pkt.stream_index == res.video_stream_index && res.video_stream_index >= 0) {
        ctx.video_packet_queue.push(std::move(pkt));
      }
    }
  }
}

void runSeparateAudioDemuxLoop(std::stop_token st,
                               iptv::ConcurrentQueue<network::MediaSegmentBundle>& audio_queue,
                               renderer::SdlAudioRenderer* audio_renderer,
                               std::atomic<bool>& stop_flag) {
  demux::TsDemuxer audio_demuxer;
  std::unique_ptr<decoder::FFmpegAudioDecoder> sep_audio_dec;
  std::string sep_audio_codec;
  while (!st.stop_requested() && !stop_flag.load(std::memory_order_acquire)) {
    auto bundle = audio_queue.pop(st);
    if (!bundle.has_value()) {
      if (st.stop_requested())
        break;
      std::this_thread::yield();
      continue;
    }
    demux::DemuxResult res;
    try {
      res = audio_demuxer.demuxExtended(std::span<const uint8_t>(bundle->raw_buffer));
    } catch (const std::exception&) {
      continue;
    }
    std::string codec =
        (res.audio_codec.empty() || res.audio_codec == "none") ? "aac" : res.audio_codec;
    if (!sep_audio_dec || codec != sep_audio_codec) {
      try {
        sep_audio_dec = std::make_unique<decoder::FFmpegAudioDecoder>(codec);
        sep_audio_codec = codec;
      } catch (const std::exception&) {
        continue;
      }
    }
    for (auto& pkt : res.packets) {
      if (stop_flag.load(std::memory_order_acquire) || st.stop_requested())
        break;
      if (pkt.stream_index == res.audio_stream_index && res.audio_stream_index >= 0) {
        try {
          auto frames = sep_audio_dec->decode(std::span<const uint8_t>(pkt.data), pkt.pts, pkt.dts);
          for (auto& f : frames) {
            if (audio_renderer)
              audio_renderer->render(std::move(f));
          }
        } catch (...) {
          continue;
        }
      }
    }
  }
}

}  // namespace iptv::player::internal
