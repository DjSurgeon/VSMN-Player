#pragma once

#include <atomic>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>

namespace iptv::network {
class NetworkComponent;
struct ParsedPlaylistBundle;
}  // namespace iptv::network

namespace iptv::player {

/** @brief Classification of HTTP/network stream fetch failures. */
enum class StreamErrorClass { None, Fatal, Transient };

/** @brief Bounded retry and exponential backoff configuration for stream fetches. */
struct StreamRetryPolicy {
  int max_fatal_attempts{1};      ///< Maximum attempts for fatal 4xx errors (401/403/404/410).
  int max_transient_attempts{5};  ///< Maximum attempts for 5xx/timeout/DNS errors.
  int initial_backoff_ms{200};    ///< First retry delay in milliseconds.
  int max_backoff_ms{2000};       ///< Upper cap on exponential backoff delay in milliseconds.
};

/** @brief Outcome produced after recording a stream fetch failure. */
struct StreamFailureDecision {
  StreamErrorClass error_class{StreamErrorClass::None};
  bool should_retry{false};
  int backoff_ms{0};
  int consecutive_failures{0};
  std::string formatted_error;
};

/** @brief Classifies an HTTP status code (0 = network/DNS/timeout) as None, Fatal, or Transient. */
[[nodiscard]] StreamErrorClass classifyHttpStatus(int http_status) noexcept;
[[nodiscard]] int extractHttpStatusFromMessage(std::string_view message) noexcept;

/** @brief Formats a structured diagnostic line for stderr and PlayerState::last_error. */
[[nodiscard]] std::string formatStreamError(int http_status, std::string_view detail,
                                            std::string_view url, std::string_view action);

/** @brief Stateful tracker computing bounded retries and exponential backoff per stream session. */
class StreamRetryTracker {
 public:
  explicit StreamRetryTracker(StreamRetryPolicy policy = {}) noexcept;

  [[nodiscard]] StreamFailureDecision recordFailure(int http_status, std::string_view detail,
                                                    std::string_view url);
  void recordSuccess() noexcept;

  [[nodiscard]] int consecutiveFailures() const noexcept { return consecutive_failures_; }
  [[nodiscard]] const std::string& lastError() const noexcept { return last_error_; }

 private:
  StreamRetryPolicy policy_;
  int consecutive_failures_{0};
  std::string last_error_;
};

[[nodiscard]] std::optional<network::ParsedPlaylistBundle> fetchPlaylistWithRetry(
    network::NetworkComponent& network, const std::string& url, std::mutex& error_mutex,
    std::string& last_error, std::atomic<bool>& fatal_error, const std::stop_token& stop_token = {},
    StreamRetryPolicy policy = {});

}  // namespace iptv::player
