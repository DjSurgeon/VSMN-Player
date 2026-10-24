#include "iptv/player/player_pipeline.hpp"

#include <cstdint>
#include <chrono>
#include <csignal>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <thread>
#include <vector>
#include <cstdlib>
#include <iostream>
#include <iomanip>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
}

#include "iptv/concurrency/concurrent_queue.hpp"
#include "iptv/decoder/ffmpeg_audio_decoder.hpp"
#include "iptv/decoder/ffmpeg_decoder.hpp"
#include "iptv/demux/ts_demuxer.hpp"
#include "iptv/network/http_client.hpp"
#include "iptv/network/http_init.hpp"
#include "iptv/network/network_component.hpp"
#include "iptv/player/playback_orchestrator.hpp"
#include "iptv/renderer/av_sync_controller.hpp"
#include "iptv/renderer/clock_pacer.hpp"
#include "iptv/renderer/opengl_renderer.hpp"
#include "iptv/renderer/pts_frame_buffer.hpp"
#include "iptv/renderer/sdl_audio_renderer.hpp"

namespace iptv::player {

using iptv::network::HttpClient;
using iptv::network::NetworkConfig;
using iptv::network::NetworkComponent;
using iptv::demux::DemuxedPacket;
using iptv::demux::TsDemuxer;
using iptv::decoder::FFmpegAudioDecoder;
using iptv::decoder::FFmpegDecoder;
using iptv::renderer::PtsFrameBuffer;
using iptv::renderer::AVSyncController;
using iptv::renderer::SdlAudioRenderer;
using iptv::renderer::OpenGLRenderer;
using iptv::renderer::ClockPacer;
using iptv::ConcurrentQueue;

struct PlayerPipeline::Impl {
  PlayerConfig config_;
  std::atomic<bool> is_running_{false};
  std::unique_ptr<PlaybackOrchestrator> orchestrator_;
  iptv::demux::TsDemuxer demuxer_;
  std::unique_ptr<iptv::decoder::FFmpegAudioDecoder> audio_decoder_;
  std::unique_ptr<iptv::decoder::FFmpegDecoder> video_decoder_;
  std::string current_audio_codec_;
  std::string current_video_codec_;
  iptv::renderer::PtsFrameBuffer video_buffer_{64};
  iptv::renderer::AVSyncController sync_controller_;
  std::unique_ptr<iptv::renderer::SdlAudioRenderer> audio_renderer_;
  std::unique_ptr<iptv::renderer::OpenGLRenderer> gl_renderer_;
  ConcurrentQueue<DemuxedPacket> video_packet_queue_;
  std::jthread demux_thread_;
  std::jthread video_decode_thread_;
  std::jthread timer_thread_;
  PlayerStats stats_{};

  Impl(PlayerConfig config) : config_(std::move(config)) {}
};

PlayerPipeline::PlayerPipeline(PlayerConfig config) : pimpl_(std::make_unique<Impl>(std::move(config))) {}

PlayerPipeline::~PlayerPipeline() { stop(); }

void PlayerPipeline::stop() {
  if (pimpl_->demux_thread_.joinable()) pimpl_->demux_thread_.request_stop();
  if (pimpl_->video_decode_thread_.joinable()) pimpl_->video_decode_thread_.request_stop();
  if (pimpl_->timer_thread_.joinable()) pimpl_->timer_thread_.request_stop();
  pimpl_->video_buffer_.abort();
  if (pimpl_->audio_renderer_) pimpl_->audio_renderer_->stop();
  if (pimpl_->orchestrator_) pimpl_->orchestrator_->stop();
  if (pimpl_->demux_thread_.joinable()) pimpl_->demux_thread_.join();
  if (pimpl_->video_decode_thread_.joinable()) pimpl_->video_decode_thread_.join();
  if (pimpl_->timer_thread_.joinable()) pimpl_->timer_thread_.join();
  iptv::network::shutdown();
}

void PlayerPipeline::run(std::atomic<bool>& stop_flag) {
  auto& cfg = pimpl_->config_;
  auto& impl = pimpl_;

  av_log_set_level(AV_LOG_ERROR);
  iptv::network::initialize();

  HttpClient http_client;
  NetworkConfig net_cfg{};
  net_cfg.timeout = std::chrono::seconds(15);
  net_cfg.ssl_verify = false;
  http_client.setNetworkConfig(net_cfg);
  auto nc = std::make_unique<NetworkComponent>(
      std::make_unique<HttpClient>(std::move(http_client)));
  impl->orchestrator_ = std::make_unique<PlaybackOrchestrator>(std::move(nc));
  impl->orchestrator_->start(cfg.url);
  auto& segment_queue = impl->orchestrator_->getQueue();

  // Set up renderers
  if (cfg.headless && !getenv("SDL_AUDIODRIVER"))
    setenv("SDL_AUDIODRIVER", "dummy", 1);
  try {
    impl->audio_renderer_ = std::make_unique<SdlAudioRenderer>(48000, 2);
  } catch (...) {}
  if (!cfg.headless) {
    try {
      impl->gl_renderer_ =
          std::make_unique<OpenGLRenderer>(cfg.window_width, cfg.window_height, false, false, true);
    } catch (...) { cfg.headless = true; }
  }
  std::cout << "[mode] " << (cfg.headless ? "HEADLESS" : "WINDOWED (OpenGL)")
            << " | Target: " << cfg.url << "\n";

  // Demux thread
  impl->demux_thread_ = std::jthread([&](std::stop_token st) {
    while (!st.stop_requested() && !stop_flag.load(std::memory_order_acquire)) {
      auto bundle = segment_queue.pop(st);
      if (!bundle.has_value()) { if (st.stop_requested()) break; std::this_thread::yield(); continue; }
      auto res = impl->demuxer_.demuxExtended(std::span<const uint8_t>(bundle->raw_buffer));

      bool vc = false, ac = false;
      if (res.audio_codec.empty() || std::strcmp(res.audio_codec.c_str(), "none") == 0) {
        if (!impl->audio_decoder_) {
          impl->audio_decoder_ = std::make_unique<FFmpegAudioDecoder>("aac");
          impl->current_audio_codec_ = "aac";
          ac = true;
        }
      } else if (res.audio_codec != impl->current_audio_codec_) {
        impl->audio_decoder_ = std::make_unique<FFmpegAudioDecoder>(res.audio_codec);
        impl->current_audio_codec_ = res.audio_codec;
        ac = true;
      }

      if (res.video_codec.empty() || std::strcmp(res.video_codec.c_str(), "none") == 0) {
        if (!impl->video_decoder_) {
          impl->video_decoder_ = std::make_unique<FFmpegDecoder>("h264");
          impl->current_video_codec_ = "h264";
          vc = true;
        }
      } else if (res.video_codec != impl->current_video_codec_) {
        impl->video_decoder_ = std::make_unique<FFmpegDecoder>(res.video_codec);
        impl->current_video_codec_ = res.video_codec;
        vc = true;
      }

      for (auto& pkt : res.packets) {
        if (stop_flag.load(std::memory_order_acquire)) break;
        if (pkt.stream_index == res.audio_stream_index && res.audio_stream_index >= 0) {
          try {
            auto frames = impl->audio_decoder_->decode(
                std::span<const uint8_t>(pkt.data), pkt.pts, pkt.dts);
            for (auto& f : frames)
              if (impl->audio_renderer_) impl->audio_renderer_->render(std::move(f));
          } catch (...) { continue; }
        } else if (pkt.stream_index == res.video_stream_index && res.video_stream_index >= 0) {
          impl->video_packet_queue_.push(std::move(pkt));
        }
      }
    }
  });

  // Video decode thread
  impl->video_decode_thread_ = std::jthread([&](std::stop_token st) {
    while (!st.stop_requested() && !stop_flag.load(std::memory_order_acquire)) {
      auto pkt = impl->video_packet_queue_.pop(st);
      if (!pkt.has_value()) continue;
      try {
        auto frames = impl->video_decoder_->decode(
            std::span<const uint8_t>(pkt->data), pkt->pts, pkt->dts);
        for (auto& f : frames) if (!impl->video_buffer_.push(std::move(f))) break;
      } catch (...) { continue; }
    }
  });

  // Timer thread
  if (cfg.duration_sec > 0) {
    impl->timer_thread_ = std::jthread([d = cfg.duration_sec, &sf = stop_flag, &vb = impl->video_buffer_](std::stop_token st) {
      auto dl = std::chrono::steady_clock::now() + std::chrono::seconds(d);
      while (!st.stop_requested() && !sf.load(std::memory_order_acquire)) {
        if (std::chrono::steady_clock::now() >= dl) {
          sf.store(true, std::memory_order_release);
          vb.abort();
          break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
      }
    });
  }

  // Pre-buffering phase
  std::cout << "[info] Pre-buffering video frames before audio start...\n";
  auto bs = std::chrono::steady_clock::now();
  while (!stop_flag.load(std::memory_order_acquire)) {
    if (impl->video_buffer_.size() >= 5) {
      std::cout << "[info] Pre-buffer ready: " << impl->video_buffer_.size() << " frames\n";
      break;
    }
    auto el = std::chrono::steady_clock::now() - bs;
    if (el >= std::chrono::seconds(2)) {
      std::cout << "[info] Pre-buffer timeout after 2s, starting audio\n";
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }
  if (impl->audio_renderer_) impl->audio_renderer_->play();

  // Main render loop
  auto st = std::chrono::steady_clock::now();
  auto ls = st;
  size_t fr = 0, lfr = 0;
  ClockPacer cp(100, 10000);
  while (!stop_flag.load(std::memory_order_acquire)) {
    if (impl->gl_renderer_ && impl->gl_renderer_->shouldClose()) {
      stop_flag.store(true, std::memory_order_release);
      impl->video_buffer_.abort();
      break;
    }
    auto fo = impl->video_buffer_.pop_for(std::chrono::milliseconds(20));
    if (!fo.has_value()) {
      if (impl->video_buffer_.isAborted() || stop_flag.load(std::memory_order_acquire)) break;
      continue;
    }
    auto f = std::move(*fo);
    int64_t pts_ms = (f.pts >= 0) ? f.pts / 1000 : 0;
    impl->sync_controller_.updateVideoPts(pts_ms);
    if (impl->audio_renderer_) {
      int64_t ap = impl->audio_renderer_->getCurrentAudioPtsMs();
      if (ap >= 0) impl->sync_controller_.updateAudioPts(ap);
    }
ClockPacer::PacingDecision dc;
   int64_t ap2 = impl->audio_renderer_ ? impl->audio_renderer_->getCurrentAudioPtsMs() : -1;
   if (ap2 >= 0) dc = cp.evaluateAudioMaster(pts_ms, ap2);
   else dc = cp.evaluate(pts_ms, std::chrono::steady_clock::now());
    if (dc.drop_frame) continue;
    if (dc.wait_ms > 0 && !cp.wait(dc.wait_ms, stop_flag)) break;
    if (!cfg.headless && impl->gl_renderer_ && impl->gl_renderer_->isContextActive()) {
      impl->gl_renderer_->render(std::move(f));
      fr++;
    } else {
      fr++;
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    auto n = std::chrono::steady_clock::now();
    double se = std::chrono::duration<double>(n - ls).count();
    if (se >= 1.0) {
      double fps = se > 0 ? double(fr - lfr) / se : 0;
      lfr = fr;
      int64_t se_ms = impl->sync_controller_.calculateSyncErrorMs();
      uint64_t un = impl->audio_renderer_
                        ? impl->audio_renderer_->getAudioStats().buffer_underruns
                        : 0;
      impl->stats_.frames_rendered = fr;
      impl->stats_.current_fps = fps;
      impl->stats_.sync_error_ms = se_ms;
      impl->stats_.buffer_underruns = un;
      std::cout << "\r[playback] Frames: " << fr << " | FPS: " << std::fixed
                << std::setprecision(1) << fps
                << " | SyncErr: " << se_ms << "ms | Underruns: " << un << "\033[K"
                << std::flush;
      ls = n;
    }
  }

  // Shutdown sequence
  if (impl->demux_thread_.joinable()) impl->demux_thread_.request_stop();
  if (impl->video_decode_thread_.joinable()) impl->video_decode_thread_.request_stop();
  if (impl->timer_thread_.joinable()) impl->timer_thread_.request_stop();
  impl->video_buffer_.abort();
  if (impl->audio_renderer_) impl->audio_renderer_->stop();
  if (impl->orchestrator_) impl->orchestrator_->stop();
  if (impl->demux_thread_.joinable()) impl->demux_thread_.join();
  if (impl->video_decode_thread_.joinable()) impl->video_decode_thread_.join();
  if (impl->timer_thread_.joinable()) impl->timer_thread_.join();
  iptv::network::shutdown();
  std::cout << "\n[shutdown] Playback stopped. Total frames rendered: " << fr << "\n";
}

PlayerStats PlayerPipeline::getStats() const { return pimpl_->stats_; }

}  // namespace iptv::player