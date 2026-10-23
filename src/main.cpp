#include "iptv/concurrency/concurrent_queue.hpp"
extern "C" {
#include <libavutil/log.h>
}
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include "iptv/decoder/decoded_frame.hpp"
#include "iptv/decoder/decoder_error.hpp"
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

using namespace iptv;
using namespace iptv::network;
using namespace iptv::player;
using namespace iptv::demux;
using namespace iptv::decoder;
using namespace iptv::renderer;

static std::atomic<bool> g_stop_flag{false};
static void signalHandler(int /*signum*/) { g_stop_flag.store(true, std::memory_order_relaxed); }

struct CliArgs {
  std::string url;
  bool headless;
  int duration;
};

CliArgs parseArgs(int argc, char* argv[]) {
  CliArgs args;
  args.url = "https://test-streams.mux.dev/x36xhzz/x36xhzz.m3u8";
  args.headless = false;
  args.duration = 0;
  bool headlessExplicit = false;

  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "-h" || arg == "--help") {
      std::cout << "Usage: iptv_player [options] [url]\n"
                   "Options:\n"
                   "  -h, --help       Print this help\n"
                   "  --headless       Force headless mode\n"
                   "  --duration N     Run for N seconds then exit\n"
                   "  url                Stream URL (default: mux test stream)\n";
      std::exit(0);
    } else if (arg == "--headless") {
      headlessExplicit = true;
    } else if (arg == "--duration" && i + 1 < argc) {
      args.duration = std::atoi(argv[++i]);
    } else if (arg[0] != '-') {
      args.url = arg;
    }
  }

  if (!headlessExplicit) {
    args.headless = (std::getenv("DISPLAY") == nullptr);
  } else {
    args.headless = true;
  }

  return args;
}

int main(int argc, char* argv[]) {
  av_log_set_level(AV_LOG_QUIET);
  std::signal(SIGINT, signalHandler);
  std::signal(SIGTERM, signalHandler);

  CliArgs cli = parseArgs(argc, argv);
  bool headless = cli.headless;
  int run_duration = cli.duration;
  std::string url = cli.url;

  iptv::network::initialize();

  HttpClient http_client;
  NetworkConfig net_config{};
  net_config.timeout = std::chrono::seconds(15);
  net_config.ssl_verify = false;
  http_client.setNetworkConfig(net_config);
  auto net_comp =
      std::make_unique<NetworkComponent>(std::make_unique<HttpClient>(std::move(http_client)));
  PlaybackOrchestrator orchestrator(std::move(net_comp));
  orchestrator.start(url);
  auto& segment_queue = orchestrator.getQueue();

  PtsFrameBuffer video_buffer(64);
  AVSyncController sync_controller;

  if (headless && std::getenv("SDL_AUDIODRIVER") == nullptr) {
    setenv("SDL_AUDIODRIVER", "dummy", 1);
  }
  std::unique_ptr<SdlAudioRenderer> audio_renderer;
  try {
    audio_renderer = std::make_unique<SdlAudioRenderer>(48000, 2);
    // Do NOT call play() yet - will be started after pre-buffering
  } catch (const std::exception& e) {
    std::cerr << "[audio] Warning: " << e.what() << "\n";
  }

  std::unique_ptr<OpenGLRenderer> gl_renderer;
  if (!headless) {
    try {
      gl_renderer = std::make_unique<OpenGLRenderer>(1280, 720, false, false, true);
    } catch (const std::exception& e) {
      std::cerr << "[video] Display warning: " << e.what() << ", falling back to headless\n";
      headless = true;
    }
  }
  std::cout << "[mode] " << (headless ? "HEADLESS" : "WINDOWED (OpenGL)") << " | Target: " << url
            << "\n";

  iptv::ConcurrentQueue<iptv::demux::DemuxedPacket> video_packet_queue;

  // Pipeline 1: Demuxer & Audio Decoder (High priority, never blocked by video)
  std::jthread demux_thread([&](std::stop_token st) {
    TsDemuxer demuxer;
    FFmpegAudioDecoder audio_decoder("aac");

    while (!st.stop_requested() && !g_stop_flag.load(std::memory_order_acquire)) {
      auto bundle = segment_queue.pop(st);
      if (!bundle.has_value()) {
        if (st.stop_requested())
          break;
        std::this_thread::yield();
        continue;
      }

      int video_idx = -1, audio_idx = -1;
      auto packets =
          demuxer.demux(std::span<const uint8_t>(bundle->raw_buffer), &video_idx, &audio_idx);

      for (auto& pkt : packets) {
        if (st.stop_requested() || g_stop_flag.load(std::memory_order_relaxed)) {
          break;
        }
        if (pkt.stream_index == audio_idx && audio_idx >= 0) {
          try {
            auto frames =
                audio_decoder.decode(std::span<const uint8_t>(pkt.data), pkt.pts, pkt.dts);
            for (auto& f : frames) {
              if (audio_renderer) {
                audio_renderer->render(std::move(f));
              }
            }
          } catch (const iptv::decoder::DecoderException&) {
            continue;
          }
        } else if (pkt.stream_index == video_idx && video_idx >= 0) {
          video_packet_queue.push(std::move(pkt));
        }
      }
    }
  });

  // Pipeline 2: Video Decoder (Paced by bounded video_buffer backpressure)
  std::jthread video_decode_thread([&](std::stop_token st) {
    FFmpegDecoder video_decoder("h264");

    while (!st.stop_requested() && !g_stop_flag.load(std::memory_order_acquire)) {
      auto pkt_opt = video_packet_queue.pop(st);
      if (!pkt_opt.has_value()) {
        if (st.stop_requested())
          break;
        std::this_thread::yield();
        continue;
      }

      try {
        auto frames = video_decoder.decode(std::span<const uint8_t>(pkt_opt->data), pkt_opt->pts,
                                           pkt_opt->dts);
        for (auto& f : frames) {
          if (!video_buffer.push(std::move(f))) {
            break;
          }
        }
      } catch (const iptv::decoder::DecoderException&) {
        continue;
      }
    }
  });

  std::jthread timer_thread;
  if (run_duration > 0) {
    timer_thread = std::jthread([run_duration, &video_buffer, &orchestrator](std::stop_token st) {
      auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(run_duration);
      while (!st.stop_requested() && !g_stop_flag.load(std::memory_order_relaxed)) {
        if (std::chrono::steady_clock::now() >= deadline) {
          std::cout << "\n[info] Duration limit reached (" << run_duration << "s). Stopping...\n";
          g_stop_flag.store(true, std::memory_order_release);
          video_buffer.abort();
          break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
      }
    });
  }

  // Startup pre-buffering: wait until video_buffer has enough frames decoded
  // (at least 5) or a 2-second timeout so demuxer has decoded the initial chunk
  // of both audio and video. This ensures audio and video start together with
  // zero startup underruns.
  std::cout << "[info] Pre-buffering video frames before audio start...\n";
  auto buffer_start = std::chrono::steady_clock::now();
  while (!g_stop_flag.load(std::memory_order_acquire)) {
    if (video_buffer.size() >= 5) {
      std::cout << "[info] Pre-buffer ready: " << video_buffer.size() << " frames\n";
      break;
    }
    auto elapsed = std::chrono::steady_clock::now() - buffer_start;
    if (elapsed >= std::chrono::seconds(2)) {
      std::cout << "[info] Pre-buffer timeout after 2s, starting audio\n";
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }

  // Now start audio so it can synchronize with video
  if (audio_renderer) {
    audio_renderer->play();
  }

  auto start_time = std::chrono::steady_clock::now();
  auto last_stats = start_time;
  size_t frames_rendered = 0;
  size_t last_frames_rendered = 0;
  ClockPacer clock_pacer(100, 10000);

  while (!g_stop_flag.load(std::memory_order_acquire)) {
    if (gl_renderer && gl_renderer->shouldClose()) {
      g_stop_flag.store(true, std::memory_order_release);
      video_buffer.abort();
      break;
    }

    auto frame_opt = video_buffer.pop_for(std::chrono::milliseconds(20));
    if (!frame_opt.has_value()) {
      if (video_buffer.isAborted() || g_stop_flag.load(std::memory_order_acquire)) {
        break;
      }
      continue;
    }

    auto frame = std::move(*frame_opt);
    int64_t pts_ms = (frame.pts >= 0) ? (frame.pts / 1000) : 0;

    sync_controller.updateVideoPts(pts_ms);
    if (audio_renderer) {
      int64_t audio_pts = audio_renderer->getCurrentAudioPtsMs();
      if (audio_pts >= 0) {
        sync_controller.updateAudioPts(audio_pts);
      }
    }

    ClockPacer::PacingDecision decision;
    int64_t audio_pts = audio_renderer ? audio_renderer->getCurrentAudioPtsMs() : -1;
    if (audio_pts >= 0) {
      decision = clock_pacer.evaluateAudioMaster(pts_ms, audio_pts);
      if (decision.discontinuity) {
        audio_renderer->resetAudioClock(pts_ms);
        decision = clock_pacer.evaluate(pts_ms, std::chrono::steady_clock::now());
      }
    } else {
      decision = clock_pacer.evaluate(pts_ms, std::chrono::steady_clock::now());
    }

    if (decision.drop_frame) {
      // Late frame dropped to maintain fluid cadence
      continue;
    }

    if (decision.wait_ms > 0) {
      if (!clock_pacer.wait(decision.wait_ms, g_stop_flag)) {
        break;
      }
    }

    if (!headless && gl_renderer && gl_renderer->isContextActive()) {
      gl_renderer->render(std::move(frame));
      frames_rendered++;
    } else {
      frames_rendered++;
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    auto now = std::chrono::steady_clock::now();
    double stat_elapsed = std::chrono::duration<double>(now - last_stats).count();
    if (stat_elapsed >= 1.0) {
      double fps = stat_elapsed > 0.0
                       ? static_cast<double>(frames_rendered - last_frames_rendered) / stat_elapsed
                       : 0.0;
      last_frames_rendered = frames_rendered;
      int64_t sync_err = sync_controller.calculateSyncErrorMs();
      uint64_t underruns = audio_renderer ? audio_renderer->getAudioStats().buffer_underruns : 0;
      std::cout << "\r[playback] Frames: " << frames_rendered << " | FPS: " << std::fixed
                << std::setprecision(1) << fps << " | Queue: " << segment_queue.size()
                << " | SyncErr: " << sync_err << "ms | Underruns: " << underruns << "\033[K"
                << std::flush;
      last_stats = now;
    }
  }

  // Orderly shutdown: stop worker first so it aborts waiting on queue, then orchestrator, then
  // buffers
  demux_thread.request_stop();
  video_decode_thread.request_stop();
  video_buffer.abort();
  if (audio_renderer) {
    audio_renderer->stop();
  }
  orchestrator.stop();
  if (demux_thread.joinable()) {
    demux_thread.join();
  }
  if (video_decode_thread.joinable()) {
    video_decode_thread.join();
  }
  iptv::network::shutdown();
  std::cout << "\n[shutdown] Playback stopped. Total frames rendered: " << frames_rendered << "\n";
  return 0;
}
