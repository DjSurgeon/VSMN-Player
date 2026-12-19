extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/frame.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
}

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "iptv/demux/ts_demuxer.hpp"

namespace {

// ─── RAII wrappers ──────────────────────────────────────────────────────────

struct FormatContextDeleter {
  void operator()(AVFormatContext* ctx) const noexcept { avformat_free_context(ctx); }
};

struct CodecContextDeleter {
  void operator()(AVCodecContext* ctx) const noexcept { avcodec_free_context(&ctx); }
};

struct FrameDeleter {
  void operator()(AVFrame* f) const noexcept { av_frame_free(&f); }
};

struct PacketDeleter {
  void operator()(AVPacket* p) const noexcept { av_packet_free(&p); }
};

struct AvioContextDeleter {
  void operator()(AVIOContext* ctx) const noexcept { avio_context_free(&ctx); };
};

using FormatCtxPtr = std::unique_ptr<AVFormatContext, FormatContextDeleter>;
using CodecCtxPtr = std::unique_ptr<AVCodecContext, CodecContextDeleter>;
using FramePtr = std::unique_ptr<AVFrame, FrameDeleter>;
using PacketPtr = std::unique_ptr<AVPacket, PacketDeleter>;
using AvioPtr = std::unique_ptr<AVIOContext, AvioContextDeleter>;

struct DemuxState {
  const uint8_t* data;
  size_t size;
  size_t pos;
};

int readFromBuffer(void* opaque, uint8_t* buf, int buf_size) {
  auto* state = static_cast<DemuxState*>(opaque);
  size_t remaining = state->size - state->pos;
  size_t to_read = std::min(static_cast<size_t>(buf_size), remaining);
  if (to_read == 0) {
    return AVERROR_EOF;
  }
  std::memcpy(buf, state->data + state->pos, to_read);
  state->pos += to_read;
  return static_cast<int>(to_read);
}

// ─── MPEG-TS demuxer ───────────────────────────────────────────────────────

}  // anonymous namespace

namespace iptv::demux {


DemuxResult TsDemuxer::demuxExtended(std::span<const uint8_t> ts_data) {
  DemuxResult result;
  av_log_set_level(AV_LOG_ERROR);

  if (ts_data.empty()) {
    return result;
  }

  // Skip one or more consecutive ID3v2 headers (HLS Packed Audio RFC 8216 §3.4)
  // and extract com.apple.streaming.transportStreamTimestamp (90kHz 8-byte BE PTS) if present.
  int64_t id3_pts_offset_us = 0;
  while (ts_data.size() >= 10 && ts_data[0] == 'I' && ts_data[1] == 'D' && ts_data[2] == '3') {
    const size_t id3_size = 10u + (static_cast<size_t>(ts_data[6] & 0x7Fu) << 21u) +
                            (static_cast<size_t>(ts_data[7] & 0x7Fu) << 14u) +
                            (static_cast<size_t>(ts_data[8] & 0x7Fu) << 7u) +
                            static_cast<size_t>(ts_data[9] & 0x7Fu);
    if (id3_size >= ts_data.size()) {
      return result;
    }
    constexpr std::string_view kOwner = "com.apple.streaming.transportStreamTimestamp";
    std::string_view tag_view(reinterpret_cast<const char*>(ts_data.data()), id3_size);
    const size_t pos = tag_view.find(kOwner);
    if (pos != std::string_view::npos && pos + kOwner.size() + 1 + 8 <= id3_size) {
      const uint8_t* p = ts_data.data() + pos + kOwner.size() + 1;
      uint64_t pts_90k = 0;
      for (int i = 0; i < 8; ++i) {
        pts_90k = (pts_90k << 8u) | p[i];
      }
      id3_pts_offset_us = av_rescale_q(static_cast<int64_t>(pts_90k), {1, 90000}, {1, 1000000});
    }
    ts_data = ts_data.subspan(id3_size);
  }

  const AVInputFormat* input_fmt = nullptr;
  if (ts_data.size() >= 2 && ts_data[0] == 0xFF && (ts_data[1] & 0xF0) == 0xF0) {
    input_fmt = av_find_input_format("aac");
  }

  // Set up AVIO and AVFormatContext
  DemuxState demux_state{ts_data.data(), ts_data.size(), 0};

  int buf_size = 32768;
  uint8_t* avio_buf = static_cast<uint8_t*>(av_malloc(buf_size));
  if (!avio_buf) {
    throw std::runtime_error("Failed to allocate AVIO buffer");
  }

  AVIOContext* raw_avio =
      avio_alloc_context(avio_buf, buf_size, 0, &demux_state, readFromBuffer, nullptr, nullptr);
  if (!raw_avio) {
    av_free(avio_buf);
    throw std::runtime_error("Failed to allocate AVIO context");
  }
  AvioPtr avio_ctx(raw_avio);

  AVFormatContext* raw_fmt = avformat_alloc_context();
  if (!raw_fmt) {
    throw std::runtime_error("Failed to allocate format context");
  }
  FormatCtxPtr fmt_ctx(raw_fmt);
  fmt_ctx->pb = avio_ctx.get();
  fmt_ctx->flags |= AVFMT_FLAG_CUSTOM_IO;

  AVFormatContext* raw_fmt_ptr = fmt_ctx.release();
  int ret = avformat_open_input(&raw_fmt_ptr, nullptr, input_fmt, nullptr);
  fmt_ctx.reset(raw_fmt_ptr);
  if (ret < 0) {
    throw std::runtime_error("Failed to open input format context");
  }

  ret = avformat_find_stream_info(fmt_ctx.get(), nullptr);
  if (ret < 0) {
    throw std::runtime_error("Failed to find stream info");
  }

  // Scan streams: set video/audio indices and codec names
  for (unsigned int i = 0; i < fmt_ctx->nb_streams; ++i) {
    AVStream* stream = fmt_ctx->streams[i];
    if (stream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && result.video_stream_index == -1) {
      result.video_stream_index = static_cast<int>(i);
      if (stream->codecpar->codec_id != AV_CODEC_ID_NONE) {
        const char* name = avcodec_get_name(stream->codecpar->codec_id);
        if (name && std::strcmp(name, "none") != 0) {
          result.video_codec = name;
        }
      }
    } else if (stream->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
      const bool is_impaired = (stream->disposition & (AV_DISPOSITION_VISUAL_IMPAIRED |
                                                       AV_DISPOSITION_HEARING_IMPAIRED)) != 0;
      const bool current_is_impaired =
          result.audio_stream_index >= 0 &&
          (fmt_ctx->streams[result.audio_stream_index]->disposition &
           (AV_DISPOSITION_VISUAL_IMPAIRED | AV_DISPOSITION_HEARING_IMPAIRED)) != 0;
      if (result.audio_stream_index == -1 || (current_is_impaired && !is_impaired)) {
        result.audio_stream_index = static_cast<int>(i);
        if (stream->codecpar->codec_id != AV_CODEC_ID_NONE) {
          const char* name = avcodec_get_name(stream->codecpar->codec_id);
          if (name && std::strcmp(name, "none") != 0) {
            result.audio_codec = name;
          }
        }
      }
    }
  }

  // Read frames via av_read_frame, convert PTS/DTS to microseconds {1, 1000000}
  PacketPtr pkt(av_packet_alloc());
  if (!pkt) {
    throw std::runtime_error("Failed to allocate packet");
  }

  while (av_read_frame(fmt_ctx.get(), pkt.get()) >= 0) {
    DemuxedPacket dp;
    dp.stream_index = pkt->stream_index;
    dp.data.assign(pkt->data, pkt->data + pkt->size);

    // Convert PTS and DTS from stream time_base to microseconds
    AVRational stream_time_base = fmt_ctx->streams[pkt->stream_index]->time_base;
    if (pkt->pts != AV_NOPTS_VALUE) {
      dp.pts = av_rescale_q(pkt->pts, stream_time_base, {1, 1000000}) + id3_pts_offset_us;
    } else {
      dp.pts = AV_NOPTS_VALUE;
    }
    if (pkt->dts != AV_NOPTS_VALUE) {
      dp.dts = av_rescale_q(pkt->dts, stream_time_base, {1, 1000000}) + id3_pts_offset_us;
    } else {
      dp.dts = AV_NOPTS_VALUE;
    }

    result.packets.push_back(std::move(dp));
    av_packet_unref(pkt.get());
  }

  return result;
}


std::vector<DemuxedPacket> TsDemuxer::demux(std::span<const uint8_t> ts_data,
                                            int* video_stream_index, int* audio_stream_index) {
  av_log_set_level(AV_LOG_ERROR);
  if (video_stream_index)
    *video_stream_index = -1;
  if (audio_stream_index)
    *audio_stream_index = -1;

  auto res = demuxExtended(ts_data);
  if (video_stream_index)
    *video_stream_index = res.video_stream_index;
  if (audio_stream_index)
    *audio_stream_index = res.audio_stream_index;
  return std::move(res.packets);
}

}  // namespace iptv::demux
