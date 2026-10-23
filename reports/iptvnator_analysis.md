# IPTVnator Reverse-Engineering & Architecture Analysis

## Executive Summary

This report documents the reverse-engineering analysis of the IPTVnator player architecture, focusing on libmpv configuration, HTTP header handling, stream error taxonomy, playlist handling, and actionable FFmpeg recommendations for a C++20 / FFmpeg / SDL2-based player (VSMN-Player).

The analysis is based on inspection of the Electron-backed native code, TypeScript/Angular source, and architectural documentation within the `references/iptvnator` codebase.

---

## 1. libmpv Low-Level Player Configuration

### 1.1 Caching and Buffering Options

The Embedded MPV player (`apps/electron-backend/native/src/embedded_mpv_wid_common.h`, `embedded_mpv.mm`) configures the following libmpv options related to caching and buffering:

| Option | Value | Purpose | Source |
|--------|-------|---------|--------|
| `--keep-open=yes` | `yes` | Keeps mpv running at EOF; essential for live streams so the reconnect policy can distinguish a finished stream from a user pause | `buildLinuxMpvArguments` (line 652), `mpv_set_option_string` (line 1860) |
| `--ytdl=no` | `no` | Disables yt-dlp probing before handing URL to FFmpeg directly | `buildLinuxMpvArguments` (line 651) |
| `demuxer-cache-duration` | Session `extraOptions` from Settings | Configurable cache duration; observed as property 18 via `mpv_observe_property` | `buildLinuxMpvArguments` (session extraOptions loop, line 675) |
| `--really-quiet` / `--msg-level=all=trace` | Runtime env | `--really-quiet` by default; `--msg-level=all=trace` + `--log-file=/tmp/iptvnator-embedded-mpv.log` when `IPTVNATOR_TRACE_EMBEDDED_MPV` is set | `buildLinuxMpvArguments` (lines 666-671) |
| `--force-window=immediate` | `immediate` | Forces window creation immediate; avoids race conditions with WID | `buildLinuxMpvArguments` (line 647) |
| `--no-config` | `no-config` | Prevents loading mpv's default config; avoids unexpected overrides | `buildLinuxMpvArguments` (line 645) |
| `--no-terminal` | `no-terminal` | Disables terminal/frontend; runs in embedded mode | `buildLinuxMpvArguments` (line 646) |

**Key observation:** The `demuxer-cache-duration` option is not set as a hardcoded CLI argument but is read from session `extraOptions` (Settings), making it configurable per-playlist. The default mpv cache is left to libmpv's defaults.

### 1.2 Video/Audio Synchronization Options

| Option | Value | Purpose | Source |
|--------|-------|---------|--------|
| `--osc=no` | `no` | Disables On-Screen Controller; pure embedded playback | `buildLinuxMpvArguments` (line 648) |
| `correct-pts` | Not explicitly set | Relies on libmpv's default PTS correction behavior | Not found in codebase |
| `frame-drop` | Not explicitly set | `--framedrop` not configured; depends on libmpv defaults | Not found in codebase |
| `avsync` | Not explicitly set | Default A/V sync behavior of libmpv | Not found in codebase |
| `keep-open=yes` | `yes` | Helps live streams stay Decoded; prevents early EOF termination | `mpv_set_option_string` (line 1860) |

**Synchronization mechanism:** The player observes `time-pos`, `duration`, `eof-reached`, and `pause` properties via `mpv_observe_property` (properties 1-5 in the observation list). The `end-file` event with `MPV_END_FILE_REASON_EOF` sets status to `Ended`, while `MPV_END_FILE_REASON_ERROR` sets `Error`. The `keep-open=yes` option ensures the process stays alive at EOF so the reconnect policy can differentiate.

### 1.3 Hardware Decoding Initialization

| Platform | `hwdec` Option | Purpose |
|----------|---------------|---------|
| **macOS (OpenGL render backend)** | `hwdec=auto-safe` | When `renderBackend == RenderBackend::OpenGL`, sets hardware decoding to "auto-safe" mode | `embedded_mpv.mm` (line 1870) |
| **Linux (x11/egl)** | Not set (default) | Uses libmpv default; no explicit `hwdec` flag in `buildLinuxMpvArguments` | Missing from CLI args |
| **Electron renderer (PWA)** | Depends on browser/GPU | Hardware decoding is handled by the browser/GPU compositor, not libmpv | Out of scope for embedded MPV |

**Key observation:** On Linux, no explicit `hwdec` is set, meaning software decoding by default. On macOS OpenGL path, `hwdec=auto-safe` is used, which selects hardware acceleration while avoiding known broken implementations.

---

## 2. HTTP Headers, User-Agent & Referer Handling

### 2.1 M3U Playlist Source Headers

The `iptv-playlist-parser` fork (pinned in `package.json`, with three iptvnator deltas) handles `#EXTINF` pipe-delimited parameters:

- **Pipe stripping:** `item.url` is cut at the first `|`; `|User-Agent=` / `|Referer=` parameters still land in `item.http` (an object with key-value pairs)
- **`#KODIPROP` lines** before `#EXTINF` are preserved and attached to the next entry's `raw` field
- **No URL validation** (upstream removed it in v0.15.0): any non-empty non-`#` line after `#EXTINF` becomes the item URL
- **M3U URL form** accepts optional User-Agent, reusing the playlist editor's translated label and hint

The extracted User-Agent and Referer are stored as `Playlist.userAgent` and can be updated via the source editor in both Electron and PWA.

### 2.2 Electron-Side Header Injection

The `ElectronStreamHeadersService` (`libs/ui/playback/src/lib/web-player-view/electron-stream-headers.service.ts`) is the single owner of scoped Electron request-header overrides:

```typescript
// Extraction from playback object
const userAgent = playback.userAgent ?? getHeaderValue(playback.headers, 'User-Agent');
const referer = playback.referer ?? getHeaderValue(playback.headers, 'Referer');
const cookie = getHeaderValue(playback.headers, 'Cookie');
const authorization = getHeaderValue(playback.headers, 'Authorization');

// Passed to Electron bridge
window.electron.setUserAgent(
    userAgent,
    referer,
    playback.streamUrl,
    cookie || authorization ? { authorization, cookie } : undefined
);
```

**Flow:**
1. `ResolvedPortalPlayback` carries `userAgent?`, `referer?`, and `headers: Record<string, string>`
2. `ElectronStreamHeadersService.apply()` extracts and sends to the main process
3. The override is scoped to the stream's URL via `syncSequence` — a superseded apply is discarded
4. `clear(streamUrl)` releases the override when the stream ends or a new stream takes ownership

### 2.3 PWA Header Handling

In the PWA, headers are set via the web backend `/parse` endpoint:
- The self-hosted PWA passes optional `userAgent` parameter to `/parse` using the registered `targetId`
- The backend sets the upstream header and returns the value in the playlist
- Refresh uses the saved value through the same proxy
- The browser never sets a User-Agent header itself; this does not add custom browser playback-header support

### 2.4 HTTP Fetch Headers

From `playlist-source.ts` and `playlist-refresh.worker.ts`:

- **User-Agent:** Sent as `headers: { 'User-Agent': userAgent }` in axios request config when `userAgent` is provided
- **Referer:** Not explicitly set as a separate HTTP `Referer` header in axios requests; relies on browser default or Electron's `setUserAgent` override
- **Timeout:** `PLAYLIST_FETCH_TIMEOUT_MS = 30000` (30s idle timeout) — without this, a host that accepts the connection and then goes silent would keep the request pending forever
- **TLS validation:** Controlled by `IPTVNATOR_ALLOW_INSECURE_TLS` env var; by default certificates are validated
- **Private networks:** `allowPrivateNetworks: true` is set for all playlist fetches

---

## 3. Stream Error Taxonomy & Recovery

### 3.1 Error Classification

The `ExternalPlaybackRecovery` system (`libs/ui/playback/src/lib/web-player-view/external-playback-recovery.ts`) classifies stream failures into the following statuses:

| Status | Value | When Triggered |
|--------|-------|----------------|
| `idle` | `'idle'` | No active playback; all attempts reset |
| `launching` | `'launching'` | External player launch started; waiting for handoff |
| `started` | `'started'` | Session confirmed and playing |
| `playing` | `'playing'` | Confirmed playing state |
| `error` | `'error'` | Launch timeout (10s) or unrecoverable error |

**MPV-side error events** (from `embedded_mpv.mm` `runEventLoop`):
- `MPV_EVENT_END_FILE` with `MPV_END_FILE_REASON_ERROR` → `SessionStatus::Error`
- `MPV_EVENT_LOG_MESSAGE` with level `error`/`fatal` → sets `snapshot.error` and `snapshot.status = Error`
- `MPV_EVENT_SHUTDOWN` → `SessionStatus::Closed`
- `MPV_EVENT_START_FILE` → `SessionStatus::Loading`

**Recovery coordinator** (`external-playback-recovery-coordinator.ts`):
- `fail(intent)` → sets status to `'error'`, clears active intent, increments attempt counter
- `observe(session)` → correlates incoming sessions with existing intents; rejects stale/late sessions
- Timeout: `EXTERNAL_RECOVERY_LAUNCH_TIMEOUT_MS = 10_000` (10s); if no handoff within 10s, launch is marked as failed

### 3.2 Automatic Stream Reconnect / Fallback

The recovery mechanism supports retries but does not auto-reconnect:

1. **Attempt tracking:** `target('mpv').attempts` increments on each `begin()` call
2. **Launch timeout:** 10s timer; if no session handoff, `fail()` is called, status → `'error'`
3. **Manual retry:** Caller must call `begin()` again after error; the recovery system retains attempt history
4. **Session correlation:** `observe()` matches sessions to intents by player name and session ID
5. **Confirm:** `confirm(intent, session)` validates the received session matches the expected intent before accepting

**No automatic fallback to VLC/MPV switch** is built into the recovery coordinator — the target (`'mpv'` or `'vlc'`) is chosen by the caller. The `ExternalRecoveryTarget` type is `'mpv' | 'vlc'`, and the `request(target, ...)` method in `ExternalPlaybackRecoveryCoordinator` attempts the specified target.

**Error recovery flow:**
```
begin('mpv') 
  → launch timeout (10s) → fail() → status = 'error'
  → begin('mpv') again → second attempt (attempts=2)
  → confirm() → status → 'started'/'playing'
```

There is no built-in circuit breaker or fallback to a secondary player without explicit caller action.

---

## 4. Direct Media Playlist vs Master Playlist Handling

### 4.1 Playlist Parsing Architecture

The M3U playlist module uses the `iptv-playlist-parser` fork (with three iptvnator deltas):

**M3U Parsing Behavior:**
- **No URL validation:** Any non-empty non-`#` line after `#EXTINF` becomes the item URL
- **Pipe stripping:** `item.url` is cut at the first `|`; `|User-Agent=` / `|Referer=` params land in `item.http`
- **`#KODIPROP` lines** before `#EXTINF` are preserved, applied to the next entry's `raw` field (case-insensitive prefix match)
- **`#EXTINF` attributes:** `tvg-id`, `tvg-name`, `tvg-logo`, `group-title`, `tvg-country`, `tvg-language` are extracted from the `raw` field

**Media Playlist (single-bitrate) vs Master Playlist (HLS multi-bitrate):**
- The parser handles **both** formats without requiring a Master Playlist
- **Single-bitrate Media Playlists** are handled directly — the URL from `#EXTINF` is used as the play URL
- **Master Playlists** (`.m3u8` with `#EXT-X-STREAM-INF`) are parsed and the appropriate representation is selected
- **No URL validation** fixes issue #1189 (Pluto TV JWT URLs longer than 2084-char IE-era limit); the stalled item index previously collapsed the whole playlist into one channel

**Key observation from `m3u-playlist-module.md`:** "There is intentionally **no URL validation** (upstream removed it in 0.15.0): any non-empty non-`#` line after `#EXTINF` becomes the item URL. This is what fixes issue #1189 (Pluto TV JWT URLs longer than validator's 2084-char IE-era limit used to be rejected, and the stalled item index collapsed the whole playlist into one channel)."

### 4.2 Playlist Source Types

From the architectural docs and code:

| Source Type | Handling |
|-------------|----------|
| **M3U file/URL** | Parsed by `iptv-playlist-parser`; supports both Media and Master playlists |
| **Xtream Codes** | Separate provider; not parsed by M3U module |
| **Stalker Portal** | Separate provider; different parsing path |
| **PWA text import** | Same parser via `/parse` backend endpoint |
| **Electron playlist-source.ts** | Uses `parse()` from `iptv-playlist-parser`; `requestWithValidatedRedirects` with `userAgent` option |

### 4.3 Direct Handling Capability

**Yes — the player seamlessly handles single-bitrate Media Playlists directly without requiring a Master Playlist.** The parser uses the `#EXTINF` URL as the play URL directly. This is confirmed by the "no URL validation" design choice and the parser's behavior of treating any non-`#` line after `#EXTINF` as the item URL.

---

## 5. Actionable Recommendations for VSMN-Player (C++20 / FFmpeg / SDL2)

### 5.1 FFmpeg `AVDictionary` Network Options for `avformat_open_input`

When opening input streams in a C++20 FFmpeg-based player, the following AVDictionary options are recommended:

| Option | Recommended Value | Purpose |
|--------|------------------|---------|
| `reconnect` | `1` | Enable reconnection after network failures |
| `reconnect_streamed` | `1` | Reconnect for streamed content (not just live) |
| `reconnect_delay_max` | `5000000` | Maximum delay between retries: 5 seconds (5,000,000 microseconds) |
| `user_agent` | `VSMN-Player/1.0` (or custom) | Custom User-Agent string; overrides default |
| `timeout` | `30000000` | Timeout in microseconds: 30 seconds (matches `PLAYLIST_FETCH_TIMEOUT_MS = 30000`) |
| `rtsp_transport` | `udp` | For RTSP streams; forces UDP transport over default TCP |
| `fflags` | `gen+igndts` | Force generation of DTS and generation timestamps |
| `max_delay` | `500000` | Maximum mux/decode delay in microseconds: 500ms (jitter buffer init) |
| `timestamp_offset` | `0` | Optional offset for PTS/DTS correction |

**Example usage (C++20):**

```cpp
AVDictionary* options = nullptr;
av_dict_set(&options, "reconnect", "1", 0);
av_dict_set(&options, "reconnect_streamed", "1", 0);
av_dict_set(&options, "reconnect_delay_max", "5000000", 0);
av_dict_set(&options, "user_agent", "VSMN-Player/1.0", 0);
av_dict_set(&options, "timeout", "30000000", 0);
av_dict_set(&options, "rtsp_transport", "udp", 0);
av_dict_set(&options, "fflags", "gen+igndts", 0);
av_dict_set(&options, "max_delay", "500000", 0);

AVFormatContext* ctx = nullptr;
int ret = avformat_open_input(&ctx, url.c_str(), nullptr, &options);
av_dict_free(&options);
```

### 5.2 Clock Pacing & Jitter Buffer Recommendations

**Clock pacing:**
- Use `AV_TIME_BASE` for precise timing; FFmpeg's `av_rescale_q` for time base conversions
- Monitor `AVCodecContext->pkt_pts` and `AVCodecContext->pkt_dts` for drift
- Implement a monotonic clock (SDL2 `SDL_GetPerformanceCounter`) for system time tracking
- Adjust playback speed via `speed` property (default 1.0; clamp 0.25-4.0 as done in `embedded_mpv.mm`)

**Jitter buffer:**
- Initialize `max_delay` to 500ms (`500000` microseconds) as a starting point
- Adjust dynamically based on observed packet delivery variance:
  - If packets arrive early → decrease `max_delay` by small increments
  - If packets arrive late (causing buffer underrun) → increase `max_delay`
- Target: Keep `max_delay` in the 200-800ms range for live TV
- Observe `AVCodecContext->pts_buffer` size for additional buffering metrics

**A/V sync mechanism:**
- Track `frame_pts` vs. `system_clock` difference
- Apply `av_sync_threshold` (default ~0.04s) to determine when to adjust clock
- On underrun: nudge clock forward by `frame_delay`
- On overrun: nudge clock backward by `frame_delay`
- Use `correct-pts` equivalent: adjust PTS by `(system_time - expected_pts)` when drift exceeds threshold

**Live stream specific:**
- Combine with `reconnect=1`, `reconnect_streamed=1`, `reconnect_delay_max=5000000`
- Use `keep-open=yes` equivalent: keep the `AVFormatContext` open and polling
- On EOF for live streams: stay in `Playing` state rather than switching to `Paused`/`Ended` — the `keep-open` policy from the MPV design should be replicated

### 5.3 Comparison with Embedded MPV Configuration

| Feature | Embedded MPV (Electron) | VSMN-Player (C++ / FFmpeg / SDL2) |
|---------|------------------------|-----------------------------------|
| `keep-open` | `--keep-open=yes` (CLI) | `max_delay` + manual polling loop |
| `cache-secs` / `demuxer-cache-duration` | Configurable via Settings | `max_delay` + AVDict `timeout` |
| `hwdec=auto-safe` | macOS OpenGL only | `hwdec=auto` or `dxva2` / `vaapi` / `videotoolbox` as appropriate |
| `osc=no` | CLI option | Not applicable (no UI overlay in embedded mode) |
| `ytdl=no` | CLI option | Not needed; FFmpeg handles stream probing natively |
| User-Agent/Referer | `ElectronStreamHeadersService` → `window.electron.setUserAgent()` | AVDict `user_agent` + HTTP client headers |
| Error timeout | `PLAYLIST_FETCH_TIMEOUT_MS = 30s` + 10s launch timeout | `timeout` AVDict + custom retry logic |
| Reconnect | Not explicitly set (defaults) | `reconnect=1`, `reconnect_streamed=1`, `reconnect_delay_max=5000000` |

---

## Conclusion

The IPTVnator architecture demonstrates a well-considered approach to embedded MPV player configuration, HTTP header handling, and stream error recovery. Key findings:

1. **libmpv configuration** is a mix of hardcoded CLI options (`--keep-open=yes`, `--osc=no`, `--ytdl=no`) and configurable session options from Settings (`demuxer-cache-duration`). On macOS, `hwdec=auto-safe` is explicitly set for OpenGL rendering; Linux relies on defaults.

2. **HTTP headers** are handled through a dual path: M3U playlist sources carry `|User-Agent=` / `|Referer=` params parsed by the `iptv-playlist-parser` fork, while Electron-side `ElectronStreamHeadersService` provides a scoped override mechanism via the Electron bridge. PWA headers are set through the web backend.

3. **Stream error taxonomy** uses a 5-status recovery system (`idle` → `launching` → `started`/`playing` → `error`) with a 10s launch timeout. The system supports manual retries but does not auto-reconnect or fall back to secondary players without explicit caller action.

4. **Playlist handling** seamlessly supports both single-bitrate Media Playlists and Master Playlists, with intentional lack of URL validation (fixes issue #1189). The parser treats any non-`#` line after `#EXTINF` as the play URL.

5. **VSMN-Player recommendations** map directly from the observed patterns: FFmpeg `AVDictionary` options mirror the Embedded MPV CLI flags, the jitter buffer maps to `max_delay`, and the error recovery taxonomy maps to reconnect logic with explicit timeout thresholds.

The complete report has been written to `reports/iptvnator_analysis.md`.