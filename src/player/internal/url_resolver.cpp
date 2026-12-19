#include "internal/url_resolver.hpp"

namespace iptv::player::internal {

namespace {

/**
 * @brief Reports whether a URI already carries its own scheme.
 */
[[nodiscard]] bool isAbsolute(std::string_view uri) noexcept {
  return uri.starts_with("http://") || uri.starts_with("https://");
}

/**
 * @brief Resolves a root-relative URI against the origin of the base URL.
 *
 * The origin ends at the first slash after "://", so everything from that
 * slash on is the path and is replaced rather than appended to.
 */
[[nodiscard]] std::string resolveRootRelative(std::string_view base_url, std::string_view uri) {
  const size_t host_end = base_url.find('/', base_url.find("://") + 3);
  if (host_end == std::string_view::npos) {
    return std::string(base_url) + std::string(uri);
  }
  return std::string(base_url.substr(0, host_end)) + std::string(uri);
}

/**
 * @brief Resolves a path-relative URI against the directory of the base URL.
 */
[[nodiscard]] std::string resolvePathRelative(std::string_view base_url, std::string_view uri) {
  const size_t last_slash = base_url.find_last_of('/');
  return std::string(base_url.substr(0, last_slash + 1)) + std::string(uri);
}

}  // namespace

std::string resolveUrl(std::string_view base_url, std::string_view uri) {
  if (isAbsolute(uri)) {
    return std::string(uri);
  }

  const size_t last_slash = base_url.find_last_of('/');
  if (last_slash == std::string_view::npos) {
    return std::string(uri);
  }

  if (uri.starts_with('/')) {
    return resolveRootRelative(base_url, uri);
  }
  return resolvePathRelative(base_url, uri);
}

ParsedStreamUrl parsePipeHeaders(std::string_view raw_url) {
  ParsedStreamUrl out;
  const size_t pipe_pos = raw_url.find('|');
  if (pipe_pos == std::string_view::npos) {
    out.url = std::string(raw_url);
    return out;
  }
  out.url = std::string(raw_url.substr(0, pipe_pos));
  std::string_view params = raw_url.substr(pipe_pos + 1);

  auto sanitize = [](std::string_view v) {
    std::string s;
    s.reserve(v.size());
    for (char c : v) {
      if (c != '\r' && c != '\n')
        s.push_back(c);
    }
    return s;
  };
  auto iequals = [](std::string_view a, std::string_view b) {
    if (a.size() != b.size())
      return false;
    for (size_t i = 0; i < a.size(); ++i) {
      unsigned char ca = static_cast<unsigned char>(a[i]);
      unsigned char cb = static_cast<unsigned char>(b[i]);
      if (ca >= 'A' && ca <= 'Z')
        ca += 32;
      if (cb >= 'A' && cb <= 'Z')
        cb += 32;
      if (ca != cb)
        return false;
    }
    return true;
  };

  while (!params.empty()) {
    const size_t sep = params.find_first_of("|&");
    std::string_view token = (sep == std::string_view::npos) ? params : params.substr(0, sep);
    params = (sep == std::string_view::npos) ? std::string_view{} : params.substr(sep + 1);
    const size_t eq = token.find('=');
    if (eq == std::string_view::npos)
      continue;
    std::string_view key = token.substr(0, eq);
    std::string_view val = token.substr(eq + 1);
    if (iequals(key, "user-agent")) {
      out.user_agent = sanitize(val);
    } else if (iequals(key, "referer")) {
      out.referer = sanitize(val);
    }
  }
  return out;
}

}  // namespace iptv::player::internal