#include "iptv/player/stream_error_policy.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <sstream>
#include <thread>
#include <variant>

#include "iptv/network/network_component.hpp"

namespace iptv::player {

int extractHttpStatusFromMessage(std::string_view message) noexcept {
  for (std::size_t i = 0; i + 2 < message.size(); ++i) {
    if (message[i] >= '1' && message[i] <= '5' && message[i + 1] >= '0' && message[i + 1] <= '9' &&
        message[i + 2] >= '0' && message[i + 2] <= '9') {
      const bool left_ok = (i == 0 || message[i - 1] < '0' || message[i - 1] > '9');
      const bool right_ok =
          (i + 3 == message.size() || message[i + 3] < '0' || message[i + 3] > '9');
      if (left_ok && right_ok) {
        const int code =
            (message[i] - '0') * 100 + (message[i + 1] - '0') * 10 + (message[i + 2] - '0');
        if (code >= 400 && code < 600) {
          return code;
        }
      }
    }
  }
  return 0;
}

StreamErrorClass classifyHttpStatus(int http_status) noexcept {
  if (http_status >= 200 && http_status < 300) {
    return StreamErrorClass::None;
  }
  if (http_status == 401 || http_status == 403 || http_status == 404 || http_status == 410) {
    return StreamErrorClass::Fatal;
  }
  if (http_status <= 0 || http_status == 408 || http_status == 429 ||
      (http_status >= 500 && http_status < 600)) {
    return StreamErrorClass::Transient;
  }
  return StreamErrorClass::Fatal;
}

std::string formatStreamError(int http_status, std::string_view detail, std::string_view url,
                              std::string_view action) {
  std::ostringstream oss;
  oss << "[stream-error] ";
  if (http_status > 0) {
    oss << "HTTP " << http_status;
  } else {
    oss << "NETWORK";
  }
  if (!detail.empty()) {
    oss << " (" << detail << ")";
  }
  if (!url.empty()) {
    oss << " | url=" << url;
  }
  if (!action.empty()) {
    oss << " | action=" << action;
  }
  return oss.str();
}

StreamRetryTracker::StreamRetryTracker(StreamRetryPolicy policy) noexcept : policy_(policy) {
  policy_.max_fatal_attempts = std::max(1, policy_.max_fatal_attempts);
  policy_.max_transient_attempts = std::max(1, policy_.max_transient_attempts);
  policy_.initial_backoff_ms = std::clamp(policy_.initial_backoff_ms, 10, 10000);
  policy_.max_backoff_ms = std::clamp(policy_.max_backoff_ms, policy_.initial_backoff_ms, 30000);
}

StreamFailureDecision StreamRetryTracker::recordFailure(int http_status, std::string_view detail,
                                                        std::string_view url) {
  const StreamErrorClass cls = classifyHttpStatus(http_status);
  if (cls == StreamErrorClass::None) {
    recordSuccess();
    return {};
  }
  ++consecutive_failures_;
  const int limit = (cls == StreamErrorClass::Fatal) ? policy_.max_fatal_attempts
                                                     : policy_.max_transient_attempts;
  const bool should_retry = consecutive_failures_ < limit;
  int backoff_ms = 0;
  if (should_retry) {
    const int shift = std::min(consecutive_failures_ - 1, 10);
    const int scaled = policy_.initial_backoff_ms * (1 << shift);
    backoff_ms = std::min(scaled, policy_.max_backoff_ms);
  }
  const std::string_view action = should_retry ? "retry" : "fail-fast";
  last_error_ = formatStreamError(http_status, detail, url, action);
  return StreamFailureDecision{cls, should_retry, backoff_ms, consecutive_failures_, last_error_};
}

void StreamRetryTracker::recordSuccess() noexcept {
  consecutive_failures_ = 0;
  last_error_.clear();
}

std::optional<network::ParsedPlaylistBundle> fetchPlaylistWithRetry(
    network::NetworkComponent& network, const std::string& url, std::mutex& error_mutex,
    std::string& last_error, std::atomic<bool>& fatal_error, const std::stop_token& stop_token,
    StreamRetryPolicy policy) {
  fatal_error.store(false, std::memory_order_release);
  StreamRetryTracker tracker(policy);
  while (!stop_token.stop_requested()) {
    auto res = network.downloadPlaylist(url);
    if (std::holds_alternative<network::ParsedPlaylistBundle>(res)) {
      tracker.recordSuccess();
      return std::get<network::ParsedPlaylistBundle>(std::move(res));
    }
    const std::string err_msg = std::holds_alternative<network::NetworkError>(res)
                                    ? std::get<network::NetworkError>(res).message
                                    : std::string("Playlist parse error");
    const auto dec = tracker.recordFailure(extractHttpStatusFromMessage(err_msg), err_msg, url);
    std::cerr << dec.formatted_error << "\n";
    {
      std::lock_guard<std::mutex> lk(error_mutex);
      last_error = dec.formatted_error;
    }
    if (!dec.should_retry) {
      fatal_error.store(true, std::memory_order_release);
      return std::nullopt;
    }
    for (int slept = 0; slept < dec.backoff_ms && !stop_token.stop_requested(); slept += 20) {
      std::this_thread::sleep_for(std::chrono::milliseconds(std::min(20, dec.backoff_ms - slept)));
    }
  }
  return std::nullopt;
}

}  // namespace iptv::player
