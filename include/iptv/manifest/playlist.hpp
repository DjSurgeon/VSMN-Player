#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace iptv::manifest {

/// Semantic alias for floating-point HLS segment durations (RFC 8216)
using FloatingSeconds = std::chrono::duration<double>;

/**
 * @brief Categorization of the parsed HLS playlist.
 */
enum class PlaylistType : uint8_t {
  Master,    ///< Master playlist containing multiple quality/bitrate variants.
  MediaVOD,  ///< Complete static playlist with the #EXT-X-ENDLIST tag.
  MediaLive  ///< Dynamic playlist with a sliding window of segments.
};

/**
 * @brief Dimensional resolution of a video stream.
 */
struct Resolution {
  uint32_t width{0};
  uint32_t height{0};

  [[nodiscard]] constexpr bool isValid() const noexcept { return width > 0 && height > 0; }
};

/**
 * @brief Individual media segment parsed from a media playlist.
 */
struct MediaSegmentRef {
  std::string_view uri{};  ///< URL of the segment (.ts / .m4s).

  FloatingSeconds duration{0.0};  ///< Precise duration from #EXTINF.
  uint64_t sequence_index{0};     ///< Absolute media sequence index.
  bool is_discontinuity{false};   ///< Timestamp jump marker (#EXT-X-DISCONTINUITY).
};

/**
 * @brief Quality variant stream within a master playlist (#EXT-X-STREAM-INF).
 */
struct VariantStreamRef {
  std::string_view uri{};             ///< URI of the media playlist.
  std::string_view codecs{};          ///< RFC 6381 identifiers (e.g., "avc1.64002a,mp4a.40.2").
  uint32_t bandwidth{0};              ///< Bitrate in bits/second.
  Resolution resolution{};            ///< Video width and height.
  double frame_rate{0.0};             ///< Frames per second (optional).
  std::string_view audio_group_id{};  ///< AUDIO group-id from #EXT-X-STREAM-INF.
};

/**
 * @brief Separate audio rendition declared via #EXT-X-MEDIA:TYPE=AUDIO.
 */
struct AudioRenditionRef {
  std::string_view group_id{};
  std::string_view uri{};
  std::string_view language{};
  bool is_default{false};
};

/**
 * @brief Pure data representation of a parsed HLS playlist.
 */
struct Playlist {
  PlaylistType type{PlaylistType::MediaVOD};
  std::chrono::seconds target_duration{0};  ///< #EXT-X-TARGETDURATION in whole seconds.
  uint64_t media_sequence{0};               ///< Initial base sequence (#EXT-X-MEDIA-SEQUENCE).
  bool has_endlist{false};                  ///< True if finalized with #EXT-X-ENDLIST.

  std::vector<MediaSegmentRef> segments{};   ///< Populated if type is MediaVOD or MediaLive.
  std::vector<VariantStreamRef> variants{};  ///< Populated if type is Master.
  std::vector<AudioRenditionRef> audio_renditions{};  ///< Populated from #EXT-X-MEDIA:TYPE=AUDIO.
};

}  // namespace iptv::manifest
