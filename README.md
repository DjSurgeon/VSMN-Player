<div align="center">
  <img src="https://via.placeholder.com/150?text=VSMN-Player" alt="VSMN-Player Logo" width="150" style="border-radius: 20px;"/>
  <h1>VSMN-Player</h1>
  <p><strong>A Production-Grade, Zero-Copy IPTV Player built in Modern C++20</strong></p>
  
  [![CI Pipeline](https://github.com/VSMN-Player/actions/workflows/ci-linux.yml/badge.svg)](https://github.com/VSMN-Player/actions)
  [![C++20](https://img.shields.io/badge/C++-20-blue.svg?style=flat-square&logo=c%2B%2B)](https://en.cppreference.com/w/cpp/20)
  [![Conan 2.0](https://img.shields.io/badge/Conan-2.0-blue?style=flat-square)](https://conan.io/)
  [![CMake](https://img.shields.io/badge/CMake-3.22+-green.svg?style=flat-square&logo=cmake)](https://cmake.org/)
  [![Docker](https://img.shields.io/badge/Docker-Ready-blue.svg?style=flat-square&logo=docker)](https://www.docker.com/)
</div>

---

## 🚀 The Vision

**VSMN-Player** is not just another media player. It's an **industrial-grade engineering showcase** designed from the ground up to demonstrate mastery of modern C++20, advanced software architecture, and highly automated DevSecOps pipelines.

Engineered with a **Zero-Copy Memory Architecture** and heavily influenced by **Data-Oriented Design (DOD)** for L1 cache alignment, this player aims to handle 4K HLS/M3U8 streams with theoretical minimum latency and CPU overhead.

## ✨ Key Technical Achievements

- **Modern C++20:** Heavy use of `std::span`, `std::variant`, Concepts, and `std::stop_token` for safe concurrency without boilerplate.
- **Zero-Copy Pipeline:** Network buffers (`ByteBuffer`) and parsed AV frames (`VideoFrame`, `AudioFrame`) are passed via move-semantics. No deep copies.
- **Data-Oriented Design (DOD):** Advanced heuristic-based `std::vector` pre-allocation using SIMD-accelerated `memmem` for HLS parsing, achieving **~600 MB/s** throughput with `O(1)` allocations on giant 5MB playlists.
- **Dependency Injection & Interfaces:** Fully testable architecture with mocked subsystems (Network) for isolated unit testing.
- **Industrial Tooling:**
  - **Static Analysis:** `clang-tidy`, `cppcheck`, and strict `clang-format` enforcement.
  - **Memory Safety:** Aggressive use of Google's `AddressSanitizer` (ASan), `UBSan`, and `ThreadSanitizer` (TSan) in the CI pipeline.
  - **Package Management:** Conan 2.0 orchestrating heavy dependencies (FFmpeg, SDL2, Dear ImGui) with absolute version pinning for reproducible builds.
- **Zero-Friction Dev Environment:** 100% Plug & Play development using VSCode DevContainers. Your host machine stays clean.

## 📦 Week 2 Decoder MVP

**Media Pipeline Architecture:** MPEG-TS demuxing (`TsDemuxer`) → Elementary streams → Video/Audio decoders → PTS-ordered frame buffer (`PtsFrameBuffer`).

- **MPEG-TS Demuxing:** `TsDemuxer` parses transport stream containers, extracting elementary video/audio packets with PTS/DTS timing.
- **Elementary Streams:** H.264 (AVC), MPEG-4 Visual video streams and AAC audio streams are routed to respective decoders.
- **Video Decoding:** `FFmpegDecoder` handles H.264/AVC decoding with B-frame reordering support via DTS propagation.
- **Audio Decoding:** `FFmpegAudioDecoder` decodes AAC and resamples to standard 48kHz, 16-bit, stereo PCM with automatic channel configuration.
- **PTS Synchronization:** Microsecond-precision PTS (`{1, 1000000}` microsecond timebase) throughout the pipeline, preserving decoding order through B-frames using DTS-based reordering.
- **Thread-Safe Frame Buffer:** `PtsFrameBuffer` uses a min-heap priority queue with 33-bit PTS wrap-around handling and FIFO tie-breaking sequence IDs, with bounded capacity blocking and cancellation abort semantics.

Supported codecs: H.264 (AVC), MPEG-4 Visual, AAC (with automatic 48kHz stereo resampling).

Microsecond-precision PTS synchronization and B-frame reordering capabilities are highlighted.

## 📺 Week 3: Renderer Component (COMPLETE ✅)

### Executive Summary
Full implementation of zero-copy video rendering (OpenGL 3.3 Core Profile) and audio playback (SDL2 PCM) synchronized via an intelligent lip-sync controller.

### Video Subsystem (OpenGL 3.3 Core)
- Zero-copy YUV420P to RGB color-space conversion using custom GLSL shaders (BT.601 standard).
- Dynamic planar texture management via YuvTextureManager with GL_UNPACK_ALIGNMENT handling.
- Pimpl-based RAII lifecycle encapsulation (OpenGLRenderer) with VSync quad rendering.
- Intelligent letterboxing/pillarboxing maintaining source aspect ratio (720p, 1080p, 4K UHD at 24-60 fps).

### Audio Subsystem (SDL2)
- SDL2 audio device callback architecture with thread-safe circular buffer (`AudioRingBuffer`, concrete `uint8_t` non-blocking `DropOldest` with `dropped_bytes_` tracking).
- Real backpressure in `SdlAudioRenderer::render()` with `base_pts_ms` advancement on ring-buffer overflow and dynamic `SwrContext` re-initialization from decoded `AVFrame`.
- Underflow handling with silence padding and underrun tracking.
- Format: 48kHz, 16-bit signed PCM, stereo.

### Lip-Sync Engine (`ClockPacer`)
- Audio-master clock synchronization (`ClockPacer`) pacing video frames against SDL2 audio playback PTS (`SyncErr: -20ms` to `-22ms`, `0` underruns verified on live streams).
- Late video frame dropping and pre-buffer coordination inside `PlayerPipeline`.

### Rigorous Verification & Metrics (`v1.0-week5`)
- **480/480** automated unit and integration tests passing green in CI (100% pass rate, 0 compiler warnings).
- **RSS Backpressure:** Bounded `ConcurrentQueue` + `PtsFrameBuffer` reduced Peak RSS by 41%–83% (RTVE La 1: `611.2 MB -> 100.8 MB`, TV3: `832.3 MB -> 153.7 MB`).
- **HLS Demuxed Audio (RFC 8216):** Parallel `#EXT-X-MEDIA:TYPE=AUDIO` download, consecutive ID3v2 skipping, ADTS AAC probing, `com.apple.streaming.transportStreamTimestamp` PTS extraction, and `DEFAULT=YES` muxed audio handling.
- **Pipe Headers:** `|User-Agent=|Referer=` URL support with strict anti-CRLF sanitization.
- **Chaos & Fault-Injection Soak (15 min):** `268/268` scenarios passed (`0` crashes, `0` hangs, Peak RSS `20.5 MB`).
- **CI - Linux (7/7 GREEN):** Code Style (`clang-format`, `shellcheck -r`, `<= 300 LOC` gate), Debug GCC & Clang (`ASan/LSan/UBSan`), `TSan` (0 data races), `Code Coverage`, and `Release Build`.
- **Code Hygiene:** 100% public headers documented in English Doxygen, 0 files > 300 LOC, 0 open GitHub issues/PRs.
- Detailed engineering logs in [DEV_LOG.md](DEV_LOG.md).

## 🖥️ Week 5: Dear ImGui GUI MVP (COMPLETE ✅)
- **Dear ImGui 1.91.5 + Shared OpenGL3/GLFW Loop**: Conan 2.0 integration (`imgui_backends`, 0 vendored files), move-only RAII + Pimpl `ImGuiOverlay`, and single-pass `video quad -> ImGui -> glfwSwapBuffers` rendering.
- **Interactive Controls & Channel Browser**: `PlaybackControlsBar` (Play/Pause/Stop/Volume/Mute), `ChannelListPanel` (`ImGuiListClipper` for 5,000+ channels), `PlaylistUrlInput` (validating & preserving `|User-Agent=|Referer=`), live `TelemetryStatusBar` (`FPS`, `SyncErr`, `Underruns`, `DropB`, bitrate, codecs), and non-blocking `ErrorNotification` toast.
- **Zapping & Concurrency**: Atomic generation-based `ChannelSwitchController` + `UiCommandDispatcher` achieving **`p50 = 0.184 µs | p95 = 0.407 µs | p99 = 0.603 µs`** across 10,000 switches on 5,000 channels (vs `< 1,000 µs` market IPTV control-plane target).
- **Local Sanitizer Gate**: `./scripts/test-sanitizers.sh --asan|--tsan|--all` — **`356/356` PASS** under ASan/LSan (0 leaks) and `3/3` PASS under TSan on `ChannelSwitchStressTest` (0 data races).

- **Optional Debug HUD (`--debug`):** Telemetry overlay is hidden by default for a clean viewer UI; pass `--debug` to `./run_player.sh <url> --debug` to display live FPS/SyncErr/codecs.
## 🏗️ Architecture Overview (Phase 5: FFmpeg Decoders & Subsystem Integration Completed)

The system strictly adheres to the **Feature-Sliced Design (FSD)**, keeping domains decoupled and testable.
*Note: We employ strict **YAGNI** (You Aren't Gonna Need IT). Speculative architecture is purged until needed. Currently, Network, Orchestrator, and FFmpeg Decoders are fully tested and functional.*

```mermaid
graph TD;
    Network[Network Subsystem <br> libcurl + Pipe Headers] -->|Zero-Copy ByteBuffer| Orchestrator
    Parser[HLS Parser <br> DOD SIMD + EXT-X-MEDIA] --> Orchestrator
    Orchestrator[Playback Orchestrator <br> Video + Audio jthreads + ABR] --> Queue[Bounded ConcurrentQueue <br> TSAN Safe]
    Queue --> Demux[TsDemuxer <br> MPEG-TS + ID3v2/ADTS]
    Demux -->|Elementary Streams| Decoders[FFmpegDecoder & FFmpegAudioDecoder]
    Decoders -->|PTS-ordered Frames| Buffer[PtsFrameBuffer]
    Buffer --> Pacer[ClockPacer <br> Audio-Master Sync]
    Pacer --> Render[OpenGLRenderer & SdlAudioRenderer <br> PlayerPipeline]
```

## 🛠️ Tech Stack

| Domain | Technology | Justification |
|--------|------------|---------------|
| **Language** | `C++20` | Leverages modern concepts, smart pointers, `std::jthread`, and `std::stop_token`. |
| **Build System** | `CMake` + `Conan 2.0` | Industry standard. Guarantees reproducible builds across Linux/macOS/Windows. |
| **Testing** | `GTest` + `gcovr` | 480/480 unit & integration tests (`>= 60%` coverage gate) plus 15-min Chaos Soak (268/268). |
| **Sanitizers** | `ASan`, `TSan`, `UBSan` | Memory leaks, Data Races, and Undefined Behavior are blocked at CI level. |
| **Decoders** | `FFmpeg (libavcodec)` | Integrated via Conan, H.264/MPEG-4/AAC decoding, dynamic `SwrContext` resampling. |
| **Renderers** | `OpenGL 3.3` + `SDL2` | Zero-copy YUV420P GLSL rendering and thread-safe PCM audio playback (`ClockPacer` sync). |
| **GUI Overlay** | `Dear ImGui 1.91.5` | Headless-testable controls, `ImGuiListClipper` channel list, live telemetry & error toast (`v1.0-week5`). |
## 🚦 Quick Start (VSCode DevContainers)

This repository is built for **Plug & Play** contribution. You don't need to install any C++ compilers locally.

1. Install [Docker](https://www.docker.com/) and [VSCode](https://code.visualstudio.com/).
2. Clone this repository.
3. Open the folder in VSCode. A prompt will appear: click **"Reopen in Container"**.
4. The container will automatically build a Linux environment, install GCC 13, CMake, FFmpeg, SDL2, and all required VSCode extensions.
5. Hit the **Build** button at the bottom bar to compile!

*(Prefer traditional terminal commands? Check out our [DOCKER.md](DOCKER.md) and [DEVELOPMENT.md](DEVELOPMENT.md) guides).*

## 📖 Deep Dive Documentation

For recruiters or developers wanting to look under the hood:

- [1️⃣ Roadmap & Decision Log](docs/initial/04_IPTV_PLAYER_ROADMAP.md) - Why we chose what we chose.
- [2️⃣ Build System & CI/CD Pipeline](docs/build.md) - How our GitHub Actions matrix works.
- [3️⃣ Testing Strategy](TESTING.md) - How we enforce correctness.
- [4️⃣ Dependency Management](docs/dependencies.md) - Why we use Conan 2.0 over submodules.
- [5️⃣ Docker Architecture](DOCKER.md) - How our multi-stage `Dockerfile.prod` produces microscopic runtime images.

## 🤝 Contributing

We welcome contributions! Please see our [CONTRIBUTING.md](CONTRIBUTING.md) for details on our code of conduct, branching strategy, and pull request process.

---

## Week 6: IPTVnator UX Parity & Architecture Hardening (COMPLETE)

- **Flicker-Free `AppHost` (`#120`–`#121`):** Persistent GLFW/OpenGL window + `GuiSession` across channel zapping and `Play -> Stop -> Play`.
- **UX Parity (`#109`–`#118`):** Fullscreen (`F`/`Esc` + 3s auto-hide), global shortcuts (`Space`, `M`, `Up/Down`, `PgUp/PgDn`), `All`/`Groups`/`Favorites` tabs, atomic `favorites.json` and `config.json`, HLS Quality & Audio selectors, buffering spinner + `Reconnect`, resizable splitter, local `.m3u` + `Refresh`, 1.5s OSD + Dark/Light theme.
- **4K & Lock-Free Hardening (`#119`, `#122`–`#125`):** `AVHWDeviceContext` probe with CPU fallback, zero-copy `NV12` (`9.4 ns/frame` vs `1.69 ms/frame` CPU copy in `reports/benchmark_nv12_4k.md`), `0 std::mutex` on audio/render/GUI hot paths (`reports/audit_lockfree_hotpaths.md`), 5-min RTVE La 1 soak (`7,591` frames, `|SyncErr| <= 21ms`, `0` underruns), and **CI - Linux 7/7 GREEN** (`356/356` ASan/LSan PASS, TSan `0` races).

## Roadmap: Where We Are Going

- **Week 7 Complete (`9/9`, `#126`–`#134` — `480/480` Tests):** `stream_error_policy` HTTP diagnostics & fail-fast, mid-stream drop recovery (caught real `stop_token` bug in `fetchMasterPlaylist`), persistence TSan crash-safety, 20-cycle RSS soak (`3.43 MB < 15 MB`), `320x240` to `4K` GUI invariants, CI 3x TSan flake-check + `--fail-under-line 60`, and `player/`/`demux/`/`network/` deep & fuzz batteries.
- **Week 7.5 (`#140`–`#152` — Open-Source Governance, Legal & v1.0 Showcase):** MIT `LICENSE`, `CODE_OF_CONDUCT.md`, `SECURITY.md`, `CODEOWNERS`, YAML Issue Forms, `CONTRIBUTING.md` overhaul, strict `main`/`develop` Branch Protection Rulesets, `google-*` `clang-tidy` & C++ standards CI gate, Doxygen (`doxygen-awesome-css`) + full product showcase on GitHub Pages, `THIRD_PARTY_LICENSES.md` (FFmpeg LGPL), `PRIVACY.md` (0 telemetry), and IPTV neutral-player disclaimer.
- **Week 8 (`#135`–`#139` — Android NDK `arm64-v8a`):** Hexagonal `IVideoSink`/`IAudioSink` ports (`-DIPTV_CORE_ONLY=ON`; only 14 desktop files in `src/`, 0 in `include/`), Android NDK Conan 2.0 toolchain, `HwAccelMode::MediaCodec`, `Oboe/AAudio` + `EGL/GLES 3.0`, and thin JNI + Jetpack Compose MVP.
