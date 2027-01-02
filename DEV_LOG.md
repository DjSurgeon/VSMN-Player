# Development Log

## Week 2 Completion
- **Decoder Hardening**: Achieved >85% code coverage across `ffmpeg_decoder.cpp`, `ffmpeg_audio_decoder.cpp`, and `ffmpeg_buffers.cpp`. Unreachable FFmpeg OOM allocations were successfully isolated and ignored to focus testing on business logic.
- **Sanitizers**: Fully integrated AddressSanitizer (ASan) and ThreadSanitizer (TSan) into the CI pipeline. Clean pass achieved (httplib threads suppressed appropriately).
- **FFmpeg Integration**: Completed automatic codec detection from bitstream (`av_probe_input_format`). Resampling logic integrated and tested rigorously using white-box and black-box strategies.
- **Stability**: Extreme inputs and corrupted frames are handled cleanly via typed `DecoderException` without leaking AVFrames or packets.

## PTS/DTS Tracking & Rescaling
- Implemented 64-bit microsecond timebase (`{1, 1000000}`) throughout `TsDemuxer`, `FFmpegDecoder`, and `FFmpegAudioDecoder`, retaining B-frame decoding order via DTS propagation.

## Thread-Safe PTS Frame Buffer
- Implemented `PtsFrameBuffer` utilizing a min-heap priority queue with 33-bit PTS wrap-around handling, FIFO tie-breaking sequence IDs, bounded capacity blocking against OOM, and cancellation abort semantics.

## Comprehensive Verification Suite
- Reached 133 passing tests (unit + stress + integration) running cleanly under ASan and TSan in Docker CI with 0 failures and zero data races.

## Hito 3: Renderer Component MVP (Week 3)

### Scope & Subsystems Completed
- **Renderer Architecture & Interfaces (REN-01, REN-02 / #59, #60)**:
  - Declared `IVideoRenderer` and `IAudioRenderer` interfaces with RAII, move-only semantics, and complete decoupling from graphics/audio SDK headers.
  - Defined decoupled `DecodedFrame` and `RenderedFrame` data structures supporting planar YUV420P video and packed PCM S16 audio.
- **Dependency & Build Integration (REN-03 / #61)**:
  - Integrated GLFW 3.4, GLEW 2.2, GLM, and SDL 2.30 via Conan and CMake with headless CI support.
- **OpenGL Video Rendering Pipeline (REN-04 – REN-08 / #62 – #66)**:
  - Implemented `OpenGLRenderer` with Pimpl idiom, Core 3.3 RAII context, and graceful offscreen/headless fallback.
  - Implemented `ShaderProgram` for GLSL 330 Core BT.601 YUV420P to RGB color space conversion with clamping.
  - Implemented `YuvTextureManager` for multi-planar texture allocation, row pitch alignment, and chroma sizing.
  - Implemented fullscreen quad rendering with VSync buffer swap.
  - Hardened aspect ratio preservation (pillarbox/letterbox viewport math) and safe teardown ordering.
- **SDL2 Audio Playback Pipeline (REN-09 – REN-13 / #67 – #71)**:
  - Implemented `SdlAudioRenderer` with ref-counted SDL audio subsystem management and clean device teardown.
  - Implemented thread-safe circular `AudioRingBuffer<T>` with `DropOldest` and `Block` policies, multi-channel frame alignment, and silence padding on underflow.
  - Integrated SDL callback audio pulling with atomic telemetry tracking (`samples_played`, `buffer_underruns`).
  - Implemented `AVSyncController` with atomic clock tracking, dynamic audio speed adjustments (0.95x - 1.05x), hysteresis band (±50ms), late frame dropping, and stream discontinuity reset (>1000ms).
- **Comprehensive Testing, Hardening & Benchmarks (REN-14 – REN-17 / #72 – #75)**:
  - Implemented full test suites in `test_opengl_renderer.cpp`, `test_sdl_audio_renderer.cpp`, `test_audio_ring_buffer.cpp`, and `test_av_sync_controller.cpp`.
  - Zero compiler warnings under `-Wall -Wextra -Wpedantic -Werror`.
  - 0 memory leaks verified by AddressSanitizer (ASan) and Valgrind Memcheck.
  - 0 race conditions verified by ThreadSanitizer (TSan).
  - Validated Google Benchmark for manifest parser: ~75 MiB/s constant throughput with exactly 2 heap allocations and 64-byte L1 cache-line layout.

### Metrics & Quality Status
- **Test Suite**: 199/199 automated unit and integration tests passing in Docker CI (100% pass rate).
- **Sanitizers**: 0 ASan leaks, 0 TSan data races.
- **Static Analysis**: 0 compiler warnings, 0 code duplicates (`dupes.sh`).
- **Release Reference**: Tagged for `v1.0-week3`.

## Hito 4: Hardening, RSS Backpressure, HLS Demuxed Audio & Pipe Headers (Week 4)

### Scope & Subsystems Completed
- **Codebase Simplification (`ponytail-audit`)**:
  - Removed ~1,400+ LOC of dead/YAGNI code (`AVSyncController`, `RenderFrame`, 4 single-implementation interfaces, redundant shell runners) and unused `glm/1.0.1` dependency.
  - Simplified `AudioRingBuffer` to a concrete `uint8_t` non-blocking `DropOldest` ring buffer (201 LOC) with explicit `ponytail:` ceiling/upgrade trigger.
  - Zero compiler warnings across `iptv_core`, `iptv_player`, `unit_tests`, and `integration_tests`.
- **Phase 1 — RSS Backpressure & Crash Hardening**:
  - Added optional bounded capacity and `abort()` to `ConcurrentQueue<T>`.
  - Bounded `PlayerPipeline` queues (`video_buffer_{20}`, `video_packet_queue_{128}`) and guarded `demuxExtended()` against corrupt segments.
  - Reduced Peak RSS by **41%–64%** across live 1080p streams: TV3 `832.3 MB -> 296.8 MB` (-64.3%), RTVE La 1 `611.2 MB -> 264.7 MB` (-56.7%).
  - Added deterministic headless `PlayerPipeline` RSS & anti-deadlock integration test (`test_pipeline_rss.cpp`).
- **Phase 2 — HLS Demuxed Audio (`#EXT-X-MEDIA:TYPE=AUDIO`) & RFC 8216 Packed Audio**:
  - Added zero-copy `AudioRenditionRef` (`std::string_view`) and `#EXT-X-MEDIA:TYPE=AUDIO` / `AUDIO=` parsing.
  - Added parallel audio rendition download in `PlaybackOrchestrator` with dedicated `HttpClient` and `audio_demux_thread_` in `PlayerPipeline`.
  - Added consecutive ID3v2 header skipping, ADTS AAC probing, and RFC 8216 `com.apple.streaming.transportStreamTimestamp` PTS extraction in `TsDemuxer`.
  - Live Rai 1 1080p: `123 underruns (SYNC_FAIL)` -> **`0 underruns`, `SyncErr: -21ms`, `25.3 FPS` (`PASS`)**.
- **Phase 3 — Pipe Headers (`|User-Agent=|Referer=`)**:
  - Added `NetworkConfig::referer`, CRLF header sanitization (`\r`/`\n` stripping) in `HttpClient`, and `parsePipeHeaders()` in `url_resolver` wired into `PlayerPipeline`.

### Metrics & Quality Status
- **Test Suite**: 227/227 automated unit and integration tests passing in Docker CI (100% pass rate; 452/452 randomized runs with 0 flakiness).
- **Commit Discipline**: Strictly enforced `1 file = 1 commit` ultra-atomic history.
- **Release Reference**: Tagged `v1.0-week4`.

---

## Hito 4.1: Audio TDD Battery, ASan/LSan Zero-Leak Hardening & 7/7 Green CI (2026-12-20)

- **Audio TDD Battery (`230 -> 241` tests, 0 warnings):**
  - `TsDemuxerTest`: RFC 8216 ID3v2 `PRIV` 90kHz PTS + ADTS extraction, consecutive ID3v2 tags, 64-case Chaos Monkey fuzzing, and latency benchmark (`< 5 ms/seg`).
  - `FFmpegAudioDecoderTest`: 440Hz sine wave RMS energy + zero-crossing pitch check (`440 ± 25 Hz`), 44.1kHz/48kHz stereo resampling, 80-packet Chaos Monkey fuzzing, and `> 5x` realtime benchmark.
  - `SdlAudioRendererTest` & `HlsLiveMockServer`: active-play backpressure (`0` dropped bytes), rapid play/pause/stop concurrency chaos, parallel HLS `#EXT-X-MEDIA:TYPE=AUDIO` rendition download.
- **Real ASan/LSan Bugs Eliminated (caught by GitHub Actions):**
  - Fixed `heap-use-after-free` in `PlaybackOrchestrator::processMediaLoop` by keeping `ParsedPlaylistBundle` alive across live playlist reloads (`016f414`, `2c26dc8`).
  - Fixed `AVIOContext::buffer` + `AVFormatContext` leaks (`5.49 MB -> 0 B`) in `TsDemuxer` and `test_pipeline_integration.cpp` (`0b4e5d9`, `d8b4424`, `d5ec9fc`).
  - Fixed `stack-use-after-scope` loop capture in `AudioRingBufferStressTest` (`cd7c9f4`).
- **Code Hygiene & Architecture Invariants:**
  - 100% public headers in `include/iptv/` documented in English Doxygen (`476e159`, `3c670c2`); 103 redundant inline `//` comments removed across `src/`.
  - 0 files > 300 LOC across `src/` and `include/` (`playback_orchestrator.cpp` 294 LOC, `player_pipeline.cpp` 286 LOC), enforced in CI.
- **GitHub & CI Status:**
  - `CI - Linux`: **7/7 jobs GREEN** (`Code Style & Linting`, `Debug GCC ASan/LSan`, `Debug Clang ASan/LSan`, `TSan`, `Code Coverage`, `Release Build`, `Pipeline Summary`).
  - `0` open issues (`#59–#79` closed), `0` open PRs (`#31`, `#36`, `#38`, `#39` rebased & squash-merged).
  - Ready for **Phase 1 Week 5: Dear ImGui GUI** and local sanitizer scripts.

## Hito 5: Dear ImGui GUI MVP (Week 5)

### Scope & Subsystems Completed
- **Local Sanitizer Gate (GUI-00 / #80)**: Added POSIX `scripts/test-sanitizers.sh` (`--asan`, `--tsan`, `--all`; `shellcheck -s sh` 0 warnings) building in gitignored `/workspace/build/{asan,tsan}`.
- **Dear ImGui & CMake Integration (GUI-02 – GUI-04 / #82 – #84)**: Integrated `imgui/1.91.5` via Conan 2.0 with GLFW/OpenGL3 bindings copied to `${generators_folder}/imgui_bindings` and isolated in `imgui_backends` (`-w`, 0 vendored files). Implemented move-only RAII + Pimpl `ImGuiOverlay` and shared `OpenGLRenderer` overlay hook (video quad -> ImGui -> `glfwSwapBuffers`).
- **Headless-Testable GUI Architecture (GUI-01, GUI-05 – GUI-11, GUI-13 / #81, #85 – #91, #93)**:
  - State & command contract: `PlayerState`, `ChannelListState`, `UiCommands`, and `UiCommandDispatcher`.
  - Pure layout math (`computeMainLayout`) with non-overlapping video/side-panel/bottom-bar regions.
  - UI components: `ChannelListPanel` (`ImGuiListClipper`), `PlaybackControlsBar` (play/pause/stop/volume/mute), `PlaylistUrlInput` (preserving `|User-Agent=|Referer=`), `TelemetryStatusBar` (traffic-light `SyncSeverity`), and `ErrorNotification` (deduplicated auto-dismiss floating toast).
- **Concurrency-safe `ChannelSwitchController` with atomic generation counter (`last-write-wins`, stale-event rejection)**.
- **Renderer Hardening**: Added `SDL_Quit()` teardown in `SdlAudioRenderer` when the last audio subsystem reference releases.
- **Exhaustive Testing, Chaos Monkey & Benchmarks (GUI-12, GUI-14, GUI-15 / #92, #94, #95)**:
  - Added 6x6 `PlayerStatus` transition matrix, parameterized `800x600..4K` layout invariants, headless `UiCommandDispatcher` tests, 12-switch headless integration stress against local `httplib::Server` (`/ok.m3u8`, `/403.m3u8`, `/500.m3u8`), 4-thread Chaos Monkey zapping, and 100% English Doxygen across all 12 GUI headers.

### Metrics & Quality Status
- **Test Suite**: `298/298` automated unit and integration tests passing in Release and ASan/LSan (0 leaks in project code).
- **Thread Safety**: `3/3` PASS under TSan on `ChannelSwitchStressTest` (0 data races, 0 deadlocks).
- **Zapping Benchmark (5,000 channels, 10,000 switches)**: `p50 = 0.184 us | p95 = 0.407 us | p99 = 0.603 us` vs `< 1,000 us` market IPTV control-plane target.
- **Code Hygiene**: 12/12 GUI headers documented in English Doxygen, all 21 GUI files `<= 132 LOC` (`<= 300 LOC` gate), `clang-format --Werror --dry-run` green, 0 compiler warnings.
- **Release Reference**: Target tag `v1.0-week5`.
### End-of-Day: Live UX/UI Hardening (2026-12-27)
- **Live Dear ImGui Wiring & QA Cheatsheet**:
  - Implemented `GuiSession` (`include/iptv/gui/gui_session.hpp`, `src/gui/gui_session.cpp`) composing all Dear ImGui 1.91.5 panels and wired live rendering into `PlayerPipeline`.
  - Authored [docs/UX_QA_CHEATSHEET.md](docs/UX_QA_CHEATSHEET.md) with copy-pasteable launch commands, real/mock test streams, multi-user QA personas, and an exhaustive error matrix.
- **Live QA Fixes Shipped & Closed**:
  - **#99 (`[UX-01]`)**: Added lock-free `SdlAudioRenderer::setVolume`/`volume` and real `int16_t` PCM gain scaling (`applyVolumeS16`) in `audioCallback`, wired to GUI `on_volume` (`14/14` `SdlAudioRendererTest` PASS).
  - **#100 (`[UX-02]`)**: Added `OpenGLRenderer::presentOverlayFrame()` and atomic `paused_` + non-blocking 60Hz ImGui refresh in `PlayerPipeline` (freezes both video & audio on `Pause`, eliminates UI freeze on 0-frame streams).
  - **#101 (`[UX-03]`)**: Made `Stop` non-destructive (keeps GLFW window + Dear ImGui alive at 60Hz) and implemented RAII stream hot-switch via `PlayerPipeline::takeNextUrl()` + `main.cpp` loop.
  - **#102 (`[UX-04]`)**: Extracted `attachGuiOverlay` and `src/player/internal/pipeline_gui_bridge.{hpp,cpp}`, reducing `src/player/player_pipeline.cpp` from `343 LOC` to **`288 LOC`**` (`<= 300 LOC` CI gate).
- **Verification & Status**:
  - **Test Suite**: `301/301` PASS under Release and ASan/LSan/UBSan (`0` warnings, `0` leaks).
  - **Tagged Release**: `v1.0-week5` (`CI - Linux` 7/7 GREEN on `1115c9f`).
  - **Next Session Backlog**: `#103` (`[UX-05]` regression suite), `#104` (`[UX-06]` Play after Stop), `#105` (`[UX-07]` `--debug` HUD flag), `#106` (`[UX-08]` collapsible Channels panel), `#107` (`[UX-09]` pure `parseM3uChannelList`), `#108` (`[UX-10]` M3U channel-list wiring).

---

### Cierre de Jornada — 28/12/2026 (UX Regression, Play-after-Stop, `--debug` HUD & Remote Ops)

- **#103 `[UX-05]` (`c656fda`, `65837e1`): Añadida suite determinista headless `tests/integration/test_ux_controls_regression.cpp` (`221 LOC`, 4 tests): escalado PCM volumen/mute (0%/50%/100% + clamp), ciclo no destructivo `Pause/Resume/Stop` con prioridad `stop > pause > play`, teardown limpio con `PlayerPipeline::takeNextUrl()`, y concurrencia lock-free bajo TSan.
- **#104 `[UX-06]` (`fc12f5b`, `8017fe2`, `e16837b`): Corregido bloqueo en `Play → Stop → Play`: `dispatchUiCommands` transiciona `Stopped → Playing` cuando no hay `current_channel_index`, y `on_switch_channel` resetea `paused = false` antes de `stop_flag = true`. Cubierto por `UiCommandDispatcherTest.PlayFromStoppedTransitionsToPlayingAndInvokesOnPlay`.
- **#105 `[UX-07]` (`5db2382..2a88e1f`): Flag CLI `--debug` opcional (`PlayerConfig::debug_overlay{false}`, `GuiOverlayHooks::show_debug_overlay{false}`): la interfaz arranca limpia por defecto y muestra el HUD de telemetría solo con `./run_player.sh <url> --debug`. Cubierto por `TelemetryStatusBarTest.DebugOverlayDefaultsToDisabled`.
- **Operativa remota & delegación (`4aa594a`, `7b94685`):** Documentada y desplegada guía `docs/REMOTE_AI_CONTROL.md` (puente Telegram ↔ `tmux` `vsmn`, servicio `systemd --user`, límite batería `BAT0` 80% persistente y Tailscale SSH de rescate). Fijado `recursive/flint-v1.1:free` en `opencode.json`.
- **Métricas verificadas:** **307/307 tests PASS** en Release y ASan/LSan (`0` leaks, `0` data races bajo TSan, `clang-format --Werror --dry-run` verde).
- **Próximo paso:** `#106` `[UX-08]` (panel lateral de canales plegable) y `#119` `[P6-11]` (`sdl_audio_renderer.cpp <= 300 LOC` antes del próximo push a CI).

---

### Cierre de Jornada — 29/12/2026 (Week 5 100% Completada + Arranque Week 6 IPTVnator UX Parity)

- **Week 5 — 100% COMPLETADA (`#106`–`#108`):**
  - **#106 `[UX-08]` (`a64fbd9..d7c7392`):** Panel lateral de canales plegable (`UiCommands::toggle_side_panel` + botón `Channels` en barra inferior + vídeo a ancho completo).
  - **#107 `[UX-09]` (`3ef9193..0a456e6`):** Parser puro IPTV `.m3u` (`parseM3uChannelList`, `94 LOC`, guarda HLS, benchmark 5,000 canales en `0.03s`, auditado contra `data/iptv-lists/free-tv/playlist.m3u8` de 2,041 canales).
  - **#108 `[UX-10]` (`6c228b8..b6c6a5d`):** Carga `.m3u` local + HTTP (`loadChannelListFromSource`) + `std::shared_ptr<const std::vector<ChannelEntry>>` zero-copy en `PlayerConfig`/`GuiSession`/`main.cpp` (0 re-parseo en zapping).
- **Week 6 — IPTVnator UX Parity (`#109`–`#112`, 4/17 completadas):**
  - **#109 `[P6-01]` (`901fff5..faf9b82`):** Fullscreen `F` / `Esc` / doble clic en vídeo + auto-hide 3s (`FullscreenOverlayState` + `OpenGLRenderer::setFullscreen`, `297 LOC <= 300`).
  - **#110 `[P6-02]` (`701e202..846247f`):** Atajos globales (`Space`, `M`, `Up`/`Down` ±5%, `PgUp`/`PgDn` circular) respetando `!io.WantTextInput` (`keyboard_shortcuts.cpp`, `55 LOC`).
  - **#111 `[P6-03]` (`ca146f3..5796830`):** Pestañas `All` / `Groups` / `Favorites` en `ChannelListPanel` con `ImGuiListClipper` O(1) (`198 LOC`, benchmark 5,000 canales en `0.03s`).
  - **#112 `[P6-04]` (`c7d11c4..caed0fc`):** Favoritos persistentes JSON cero dependencias con escritura atómica `.tmp` + `rename` en `~/.config/vsmn-player/favorites.json` (`favorites_store.cpp`, `145 LOC`).
- **Métricas verificadas:** **328/328 tests PASS** en Release y ASan/LSan (`0` leaks, `0` warnings, `clang-format --Werror --dry-run` verde).
- **Próximo paso:** `#113` `[P6-05]`.


## 2026-12-30 — Week 6 UX Parity Batch 2 (#113–#118)
- **Week 6 — IPTVnator UX Parity (`#113`–`#118`, 10/17 completadas):**
  - **#113 `[P6-05]` (`f0a35f5..59021a9`):** Configuración extensible `config.json` (`schema_version=1`, tolerancia a claves desconocidas, MRU `<= 10`, arranque sin argumentos `./run_player.sh` restaurando última sesión; `config_store.cpp`, `252 LOC`).
  - **#114 `[P6-06]` (`c34bce5..dc351bb`):** Selectores de calidad HLS (`Auto`/`1080p`/`720p`) y pista de audio en `PlaybackControlsBar` + `UiCommands` + `UiCommandDispatcher`.
  - **#115 `[P6-07]` (`f227a9f..c761e91`):** Spinner de buffering no bloqueante (`Loading`/carga de playlist/stall) + botón `Reconnect` (`Error` o stall `>= 4s`) en `loading_overlay.{hpp,cpp}` (`90 LOC`) + `UiCommands::reconnect`.
  - **#116 `[P6-08]` (`d9f7eb8..64b97f8`):** Panel lateral redimensionable (`clampSidePanelWidth` `[200, 500]px`, persistido en `config.json`) + splitter arrastrable en `GuiSession` + auto-scroll al canal activo (`computeAutoScrollY`).
  - **#117 `[P6-09]` (`73c3e2f..5d2ff71`):** Soporte de ficheros locales `.m3u`/`.m3u8` en `validatePlaylistUrlInput` + botón `Refresh` en `PlaylistUrlInput` (`103 LOC`).
  - **#118 `[P6-10]` (`1bfe5a2..7037c4b`):** Badge OSD translúcido (`1.5s`, fade-out `0.3s`) en atajos de volumen/canal + toggle tema `Dark`/`Light` persistido en `config.json` (`osd_overlay.cpp`, `75 LOC`).
- **Métricas verificadas:** **343/343 tests PASS** en Release y ASan/LSan (`0` leaks, `0` warnings, `clang-format --Werror --dry-run` verde, todos los módulos `<= 300 LOC`).
- **Próximo paso:** `#119` `[P6-11]`.

## 2026-12-31 — Week 6 Complete (#119–#125) & 5-Min Live Soak QA
- **Week 6 — IPTVnator UX Parity & Architecture Hardening (`17/17` COMPLETE):**
  - **#119 `[P6-11]` (`0eaa56d..22fb40c`):** Refactor `sdl_audio_renderer.cpp` (`319 -> 283 LOC <= 300`) extrayendo `pcm_volume.hpp` y `sdl_audio_init.hpp`.
  - **#120 `[P6-12]` (`941f184..4a4a84b`):** `AppHost` persistente (`app_host.{hpp,cpp}`, `201 LOC <= 300`) con modo headless y hot-swap thread-safe de hooks.
  - **#121 `[P6-13]` (`de91a1a..10fee8f`):** `PlayerPipeline` desacoplado de `AppHost` (`300 LOC <= 300`) + `AppHost` elevado fuera del `while` en `main.cpp` (zapping sin parpadeo).
  - **#122 `[P6-14]` (`8c26acb..48f89c1`):** Módulo RAII `hw_accel.{hpp,cpp}` (`VAAPI`/`CUDA`/`VideoToolbox` con fallback CPU silencioso) integrado en `FFmpegDecoder`.
  - **#123 `[P6-15]` (`0982a28..ac3abe5`):** `PixelFormat::NV12` + `nv12_layout.hpp` zero-copy + `YuvTextureManager::uploadNv12` (`GL_RED` + `GL_RG`) + Chaos Monkey (2,000 iter) + Benchmark 4K 60fps (`9.4 ns/frame` vs `1.69 ms/frame` CPU copy en `reports/benchmark_nv12_4k.md`).
  - **#124 `[P6-16]` (`21786c7..5d467ef`):** Auditoría lock-free (`0 std::mutex` en audio/render/GUI hot paths en `reports/audit_lockfree_hotpaths.md`) + test de estrés TSan 4 hilos × 2,000 iteraciones (`0` data races).
  - **#125 `[P6-17]`):** Soak test headless `5 min`: RTVE La 1 **PASS** (`7,591` frames, `25.32 FPS`, `|SyncErr| <= 21ms`, `0` underruns, `0` DropB); `UX_QA_CHEATSHEET.md` actualizado.
- **Métricas finales Week 6:** **356/356 PASS** en ASan/LSan (`0` leaks, `0` UB), **TSan 0 data races**, Release `0` warnings.
- **Próximo paso:** Week 7 (`[W7-01]` logging HTTP + fail-fast en streams caídos).
- **CI & Roadmap Closeout (`2026-12-31`):** `CI - Linux` (`52988786713`) **7/7 GREEN** en `origin/develop` (`86b6e18`); auditoría Fase 0 (`587e588`, `reports/coverage_gap_audit.md`) confirmó solo `14` archivos desktop en `src/` (`0` en `include/`); creados milestones **Week 7** (`#126`–`#134`, rumbo a `500+` tests) y **Week 8** (`#135`–`#139`, Android NDK `arm64-v8a`); GitHub Pages (`docs/index.md`) y `README.md` sincronizados.

---

## 2027-01-02 — Week 7 Closeout: Resilience, Memory & E2E Hardening (9/9 CLOSED, 480/480 Tests)

Completed all 9 issues in Milestone **Week 7 - Resilience, Memory & E2E Hardening** (`#126`–`#134`), growing the automated suite from **356 -> 480 tests** (+124 high-signal unit, integration, RSS soak, chaos monkey, and fuzz tests) with 100% triple sanitizer verification (Release + ASan/LSan/UBSan + TSan).

| Issue | Scope | Tests Added | Key Outcome |
| :--- | :--- | :---: | :--- |
| `#126` `[W7-01]` | `stream_error_policy` HTTP diagnostics & fail-fast | +12 | Fatal `401/403/404/410` fail-fast; transient `5xx`/network backoff (`200ms..2000ms`) |
| `#127` `[W7-02]` | Mid-stream drop recovery over `httplib::Server` | +6 | Caught & fixed real `stop_token` propagation bug in `fetchMasterPlaylist` (`21.4s -> 3.5s`) |
| `#128` `[W7-03]` | Persistence crash-safety (`config_store` + `favorites_store`) | +10 | v0/v99 schema, truncated JSON, orphan `.tmp`, 1,000-iter Chaos Monkey, 4-thread TSan |
| `#129` `[W7-04]` | Memory RSS ceiling soak (`/proc/self/statm`) | +4 | 20-cycle `AppHost` zapping RSS delta `3.43 MB < 15 MB`, 0 leaks |
| `#130` `[W7-05]` | GUI/UX E2E invariants (`320x240` to `4K`) | +12 | 5,000 channels/100 groups, shortcuts, fullscreen, OSD/theme, 3,000-iter Chaos Monkey |
| `#131` `[W7-06]` | CI strict 3x TSan flake-check + coverage gate | — | `--repeat until-fail:3` (no `|| true`) + `gcovr --fail-under-line 60` + `--flake` script |
| `#132` `[W7-07]` | `player/` deep unit suite (`AppHost` + components) | +30 | Full lifecycle, move semantics, hook swaps, `StreamRetryTracker` boundaries |
| `#133` `[W7-08]` | `demux/` TS/ID3v2/ADTS fuzz & edge-case battery | +25 | Truncated/corrupt TS, synchsafe ID3v2, ADTS zero-len, 5,000-iter Chaos Monkey |
| `#134` `[W7-09]` | `network/` HTTP redirect, status, header & concurrency matrix | +25 | `301/302/307/308`+loop, `204..503`+retry, headers, timeout, `stop_token`, 4-thread TSan |

**Next Milestone:** Week 8 — Android NDK (`arm64-v8a`) Portability (`#135`–`#139`).

**CI & Next Milestone Verification (EOD 2027-01-02):**
- `CI - Linux` (`run 53285684124`, commit `29d1c5b`): **7/7 GREEN** (`480/480` clang+gcc ASan/LSan/UBSan, 3x TSan flake-check `0` races, `gcovr --fail-under-line 60` PASS, Release Build PASS).
- Planned **Milestone #13 (`Week 7.5 - Open-Source Governance & Repo Hardening`, `#140`–`#152`)** covering MIT/CoC/SECURITY, CODEOWNERS, YAML Issue Forms, strict Branch Protection Rulesets, Google C++ style gates, Doxygen + GitHub Pages product showcase, LinkedIn launch kit, FFmpeg LGPL `THIRD_PARTY_LICENSES.md`, `PRIVACY.md`, and IPTV neutral-player disclaimer.
