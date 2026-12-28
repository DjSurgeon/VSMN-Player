#include <atomic>
#include <csignal>
#include <iostream>
#include <string>

#include "iptv/player/player_pipeline.hpp"

namespace {
std::atomic<bool> g_stop_flag{false};
void signalHandler(int) { g_stop_flag.store(true, std::memory_order_release); }
}  // namespace

int main(int argc, char* argv[]) {
  if (argc < 2) {
    std::cout << "Usage: " << argv[0]
              << " <stream_url_or_playlist.m3u8> [--headless] [--debug] [--duration <sec>]\n";
    return 1;
  }
  std::signal(SIGINT, signalHandler);
  std::signal(SIGTERM, signalHandler);

  iptv::player::PlayerConfig config;
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "--headless")
      config.headless = true;
    else if (arg == "--debug")
      config.debug_overlay = true;
    else if (arg == "--duration" && i + 1 < argc)
      config.duration_sec = std::stoi(argv[++i]);
    else if (arg.rfind("--", 0) != 0 && config.url.empty())
      config.url = arg;
  }
  if (config.url.empty())
    return 1;

  try {
    while (!g_stop_flag.load(std::memory_order_acquire)) {
      iptv::player::PlayerPipeline pipeline(config);
      pipeline.run(g_stop_flag);
      auto next_url = pipeline.takeNextUrl();
      if (next_url.has_value() && !next_url->empty()) {
        config.url = *next_url;
        g_stop_flag.store(false, std::memory_order_release);
        continue;
      }
      break;
    }
  } catch (const std::exception& e) {
    std::cerr << "[fatal] " << e.what() << "\n";
    return 1;
  }
  return 0;
}
