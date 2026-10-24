# IPTVnator Testing Architecture Audit & VSMN-Player Roadmap

## Executive Summary

This report documents the deep architectural audit of the testing infrastructure in `references/iptvnator`. It analyzes its mock streaming servers, native MPV verification, performance/cancellation probes, and parser edge-case suites, and defines a concrete C++20 / GoogleTest roadmap to elevate VSMN-Player's test suite from 218 tests to industry-leading robustness.

---

## 1. Mock Streaming Servers Architecture

IPTVnator integrates two standalone mock servers: `stalker-mock-server` and `xtream-mock-server`.

### 1.1 Xtream Codes Mock Server (`apps/xtream-mock-server`)
- **Endpoints Mocked**:
  - `GET /player_api.php`: Authentication and server info (`username`, `password`, `auth: 1`, `server_info`, `user_info`).
  - `GET /player_api.php?action=get_live_categories`: Live stream categories with IDs and names.
  - `GET /player_api.php?action=get_live_streams`: Live streams array with stream IDs, names, logos, EPG channel IDs, and container formats.
  - `GET /player_api.php?action=get_vod_categories` & `get_vod_streams`: VOD catalog.
  - `GET /player_api.php?action=get_series_categories` & `get_series`: Multi-season TV series catalog.
  - `GET /player_api.php?action=get_short_epg` & `get_simple_data_table`: XMLTV/JSON EPG schedules.
  - `GET /xmltv.php`: Raw XMLTV EPG data.
- **Scenario State Management**:
  - Configurable scenarios via `scenarios.ts`: `valid-credentials`, `expired-account`, `empty-catalog`, `malformed-json`, `slow-connection` (delayed responses).
- **Stream Serving**:
  - Serves synthetic `.m3u8` playlists and test `.ts` video segments to simulate real playback without external internet dependencies.

### 1.2 Stalker Middleware Mock Server (`apps/stalker-mock-server`)
- **Endpoints Mocked**:
  - `GET /stalker_portal/api/v1/`: Handshake and authorization token acquisition (`type=stb&action=handshake`).
  - `GET /stalker_portal/api/v1/?type=itv&action=get_all_channels`: ITV channel list with genres, numbers, and stream URLs.
  - `GET /stalker_portal/api/v1/?type=itv&action=create_link`: Temporary tokenized stream URL generation.
  - `GET /stalker_portal/api/v1/?type=epg&action=get_simple_data_table`: EPG schedule queries.

### 1.3 Native C++ Mapping for VSMN-Player
- **Technology**: `httplib::Server` (already declared in VSMN-Player's Conan dependencies `httplib::httplib`!).
- **Integration Test Harness**:
  - Spawn in-process embedded HTTP mock server on random localhost port (`server.bind_to_any_port("127.0.0.1")`).
  - Mock live sliding-window HLS playlists (`#EXTM3U`, incrementing `#EXT-X-MEDIA-SEQUENCE`, appending dynamic `.ts` segment chunks).
  - Simulate network chaos: injected HTTP 403 Forbidden, 500 Internal Error, slow transfer (1 byte/sec), truncated TS files, and unexpected TLS resets.

---

## 2. Native MPV Integration & Frame Verification

### 2.1 IPTvnator MPV E2E Testing (`apps/electron-backend-e2e`)
- **Native Verification Pattern**:
  - `embedded-mpv-frame-copy-packaged-filesystem.tests.ts`: Tests that libmpv binary starts, attaches to window ID (`wid`), and extracts rendered frames via OpenGL pixel buffer (`glReadPixels`).
  - `embedded-mpv-series-stream-drop.e2e.ts`: Tests behavior when network disconnects mid-stream (checks that player emits error event, attempts recovery, and cleans up native resources without leaking file descriptors).

### 2.2 Native C++ Mapping for VSMN-Player
- **Headless OpenGL Verification (`EGL` / Offscreen PBuffer)**:
  - In `integration_tests`: Initialize OpenGL in headless/offscreen mode (already supported in `OpenGLRenderer`!).
  - Feed synthetic decoded video frame to `OpenGLRenderer`.
  - Use `glReadPixels` to read back framebuffer and assert RGB/YUV pixel color match (proving shader pipeline works correctly without physical monitor).
- **Audio Clock Pacer & DMA Simulation**:
  - Mock SDL audio callback in GoogleTest with simulated time progression.
  - Assert that `getCurrentAudioPtsMs()` extrapolates continuously without jumping or drifting.

---

## 3. Performance & Memory Probes

### 3.1 IPTvnator Probes (`apps/electron-backend-e2e/src/performance`)
- **Probes Implemented**:
  - `m3u-import-report.spec.ts`: Tests parsing of massive 50,000-channel playlists. Measures peak memory (RSS) and duration.
  - `database-worker-post-gc-report.spec.ts`: Asserts that after closing a stream or clearing a playlist, memory returns to baseline (zero leaks).
  - `m3u-refresh-cancellation-report.ts`: Tests cooperative cancellation: when user switches channel or aborts download, worker terminates in <50ms without blocking.

### 3.2 Native C++ Mapping for VSMN-Player
- **RSS & Memory Leak Benchmarking**:
  - Read `/proc/self/status` `VmRSS` before and after 100 iterations of segment demuxing/decoding.
  - Verify that peak RSS remains bounded (<150MB) and no memory growth occurs across segment reloads.
- **Cancellation Latency Test**:
  - Start `PlaybackOrchestrator` on live stream, call `stop()`, and assert that `worker_thread_` joins in less than 100ms (verifying interruptible sleep).

---

## 4. Playlist & Parser Edge Case Test Suites

### 4.1 Edge Cases Covered in IPTvnator
- **M3U Pipe Headers**: URLs formatted with VLC pipe syntax: `http://stream.m3u8|User-Agent=CustomAgent|Referer=http://site.com`.
- **JWT & Pluto TV Super-Long URLs**: URLs exceeding 2084 characters with signed query parameters and `#EXT-X-SESSION-DATA`.
- **Catchup & Timeshift Attributes**: `#EXTINF:-1 catchup="shift" catchup-days="7" catchup-source="http://..."`.
- **Multi-audio & Subtitles Grouping**: Independent `#EXT-X-MEDIA:TYPE=AUDIO` and `TYPE=SUBTITLES` linked by `GROUP-ID` across video variants.
- **Byte-Range Segments**: `#EXT-X-BYTERANGE:length[@offset]` for monolithic TS/MP4 files.

### 4.2 Native C++ Mapping for VSMN-Player
- Extend `tests/unit/manifest/test_playlist_m3u8_parser.cpp` and `test_playlist_attribute_scanner.cpp` to parse:
  1. VLC pipe options (`|User-Agent=`, `|Referer=`).
  2. Byte-range tags (`#EXT-X-BYTERANGE`).
  3. Super-long signed JWT query URLs (>2048 chars).
  4. Audio group associations in master playlists.

---

## 5. Actionable Roadmap & Priority Test Tasks for VSMN-Player

Based on this audit, we can expand VSMN-Player's test battery with 3 major test modules:

1. **Test Module 1: In-Process HLS Live Streaming Mock Server (`tests/integration/test_mock_hls_server.cpp`)**
   - Uses `httplib::Server` on localhost.
   - Serves dynamic live sliding-window M3U8 (`#EXT-X-MEDIA-SEQUENCE` advancing every 1s).
   - Tests `PlaybackOrchestrator` live refresh, sequence deduplication, and instantaneous `stop()` cancellation under real HTTP traffic.

2. **Test Module 2: A/V Sync Stress & Jitter Clock Benchmark (`tests/unit/renderer/test_audio_video_sync_stress.cpp`)**
   - Tests `ClockPacer` and `SdlAudioRenderer` under extreme network jitter:
     - Audio arrives 1.5s late → verifies video slows down / catches up.
     - Video arrives 1.5s late → verifies video drops frames to reach audio.
     - Discontinuity jump (+10s or -10s) → verifies audio buffer flush and smooth re-anchoring.

3. **Test Module 3: Advanced M3U8 Parser Edge Cases (`tests/unit/manifest/test_playlist_edge_cases.cpp`)**
   - Tests VLC pipe syntax (`|User-Agent=...|Referer=...`).
   - Tests byte-range tags (`#EXT-X-BYTERANGE`).
   - Tests malformed tags and Pluto TV long JWT URLs without crashes.
