#include <atomic>
#include <chrono>
#include <csignal>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "iptv/gui/config_store.hpp"
#include "iptv/gui/m3u_channel_parser.hpp"
#include "iptv/network/http_client.hpp"
#include "iptv/player/app_host.hpp"
#include "iptv/player/player_pipeline.hpp"

namespace {
std::atomic<bool> g_stop_flag{false};
void signalHandler(int) { g_stop_flag.store(true, std::memory_order_release); }

void tryLoadPlaylist(iptv::player::PlayerConfig& config, std::string_view source) {
  iptv::network::HttpClient http;
  const iptv::gui::TextFetcher fetcher =
      [&http](std::string_view url) -> std::optional<std::string> {
    const auto res = http.download(std::string(url), std::chrono::seconds(8));
    if (res.isSuccess() && !res.getBody().empty()) {
      const auto& b = res.getBody();
      return std::string(b.begin(), b.end());
    }
    return std::nullopt;
  };
  auto parsed = iptv::gui::loadChannelListFromSource(source, fetcher);
  if (!parsed.empty()) {
    std::cout << "[playlist] Loaded " << parsed.size() << " channels from " << source << "\n";
    config.url = parsed[0].url;
    config.initial_channels =
        std::make_shared<const std::vector<iptv::gui::ChannelEntry>>(std::move(parsed));
    config.initial_channel_index = 0;
  }
}
}  // namespace

int main(int argc, char* argv[]) {
  std::signal(SIGINT, signalHandler);
  std::signal(SIGTERM, signalHandler);

  const auto cfg_path = iptv::gui::defaultConfigPath();
  iptv::gui::AppConfig app_cfg = iptv::gui::loadAppConfig(cfg_path);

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
  if (config.url.empty()) {
    if (!app_cfg.last_playlist_url.empty()) {
      config.url = app_cfg.last_playlist_url;
      std::cout << "[session] Restoring last playlist: " << config.url << "\n";
    } else {
      std::cout << "Usage: " << argv[0]
                << " [stream_url_or_playlist.m3u8] [--headless] [--debug] [--duration <sec>]\n";
      return 1;
    }
  }

  try {
    const std::string initial_source = config.url;
    iptv::gui::recordRecentPlaylist(app_cfg, initial_source);
    iptv::gui::saveAppConfig(cfg_path, app_cfg);
    tryLoadPlaylist(config, initial_source);
    iptv::player::AppHostConfig host_cfg;
    host_cfg.width = config.window_width;
    host_cfg.height = config.window_height;
    host_cfg.headless = config.headless;
    host_cfg.initial_url = config.url;
    host_cfg.debug_overlay = config.debug_overlay;
    host_cfg.initial_channels = config.initial_channels;
    host_cfg.initial_channel_index = config.initial_channel_index;
    iptv::player::AppHost host(std::move(host_cfg));
    config.host = &host;
    while (!g_stop_flag.load(std::memory_order_acquire) && host.isWindowOpen()) {
      iptv::player::PlayerPipeline pipeline(config);
      pipeline.run(g_stop_flag);
      auto next_url = pipeline.takeNextUrl();
      if (next_url.has_value() && !next_url->empty()) {
        bool matched_existing = false;
        if (config.initial_channels) {
          for (std::size_t idx = 0; idx < config.initial_channels->size(); ++idx) {
            if ((*config.initial_channels)[idx].url == *next_url) {
              config.initial_channel_index = idx;
              config.url = *next_url;
              matched_existing = true;
              break;
            }
          }
        }
        if (!matched_existing) {
          config.url = *next_url;
          iptv::gui::recordRecentPlaylist(app_cfg, *next_url);
          iptv::gui::saveAppConfig(cfg_path, app_cfg);
          tryLoadPlaylist(config, *next_url);
        }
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
