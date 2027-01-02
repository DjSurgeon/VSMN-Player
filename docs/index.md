# VSMN-Player: High-Performance C++20 IPTV Engine

Welcome to the technical documentation of **VSMN-Player**, a next-generation IPTV streaming engine built entirely in Modern C++20.

## 🚀 Mission Statement

Our goal is to build an industrial-grade, zero-copy video streaming pipeline capable of handling massive HLS/MPEG-TS manifests with zero dropped frames. This engine is built from the ground up for maximum performance, deterministic memory management, and rigorous thread safety.

## 🔑 Key Architectural Pillars

* **Zero-Copy Native:** Elimination of unnecessary memory allocations from network socket to OpenGL/SDL2 renderers.
* **Bounded RSS Backpressure:** Bounded `ConcurrentQueue` and `PtsFrameBuffer` keep Peak RSS under ~155 MB on 1080p live streams.
* **HLS Demuxed Audio & Pipe Headers:** RFC 8216 `#EXT-X-MEDIA:TYPE=AUDIO` (ID3v2/ADTS) parallel downloads and `|User-Agent=|Referer=` with CRLF sanitization.
* **Thread-Safety & Chaos Hardening:** Validated by 480/480 GTest checks, strict 3x ThreadSanitizer (TSan) flake-check, `--fail-under-line 60` coverage gate, and a 15-minute Chaos Soak (`268/268` passed, `0` crashes/hangs).

* **Dear ImGui GUI MVP (Week 5):** Headless-testable controls, `ImGuiListClipper` channel list, `|User-Agent=|Referer=` URL validation, live telemetry status bar, non-blocking error toast, and sub-microsecond control-plane zapping (`p50 = 0.184 µs | p99 = 0.603 µs`).
## 🏗️ Architecture Overview

```mermaid
graph TD
    subgraph Network Layer
        HC[HttpClient + Pipe Headers] --> |Zero-Copy Payload| HR[HttpResponse]
    end

    subgraph Pipeline
        HR --> |M3U8 Data| HLS[HLS Parser + EXT-X-MEDIA]
        HLS --> |Parsed Playlist| ORC[PlaybackOrchestrator]
        ORC --> |Bounded Segments| CQ[ConcurrentQueue]
        CQ --> |MPEG-TS / ID3v2-ADTS| DMX[TsDemuxer]
        DMX --> |Elementary Streams| DEC[FFmpegDecoder / FFmpegAudioDecoder]
        DEC --> |PTS Frames| BUF[PtsFrameBuffer + ClockPacer]
        BUF --> |Synced A/V| REN[OpenGLRenderer / SdlAudioRenderer]
    end

    subgraph Core Features
        Jitter[Jitter & Backoff] -.-> HC
        ABR[ABR Manager] -.-> ORC
        PL[PlayerPipeline] -.-> REN
    end

    style HC fill:#3f51b5,stroke:#fff,stroke-width:2px,color:#fff
    style HR fill:#3f51b5,stroke:#fff,stroke-width:2px,color:#fff
    style HLS fill:#009688,stroke:#fff,stroke-width:2px,color:#fff
    style ORC fill:#ff9800,stroke:#fff,stroke-width:2px,color:#fff
    style CQ fill:#9c27b0,stroke:#fff,stroke-width:2px,color:#fff
    style DMX fill:#e91e63,stroke:#fff,stroke-width:2px,color:#fff
    style DEC fill:#e91e63,stroke:#fff,stroke-width:2px,color:#fff
    style BUF fill:#607d8b,stroke:#fff,stroke-width:2px,color:#fff
    style REN fill:#2e7d32,stroke:#fff,stroke-width:2px,color:#fff
```

Explore the documentation through the navigation menu to deep dive into our network layer, CI/CD pipelines, and API references.

## Week 7 Complete (9/9, 480 Tests) & Roadmap (Week 8)

- **Week 6 Complete (17/17, CI - Linux 7/7 GREEN):** Persistent `AppHost` flicker-free zapping, Fullscreen (`F`/`Esc`), global shortcuts, `All`/`Groups`/`Favorites` tabs, atomic `favorites.json` and `config.json`, HLS Quality & Audio selectors, buffering spinner + `Reconnect`, resizable splitter, local `.m3u` + `Refresh`, 1.5s OSD + Dark/Light theme, `AVHWDeviceContext` CPU fallback, zero-copy `NV12` 4K (`9.4 ns/frame`), and `0 std::mutex` lock-free hot-path audit (`356/356` ASan/LSan PASS, TSan `0` races).
- **Week 7 Complete (`9/9`, `#126`–`#134`, `480/480` Tests):** `stream_error_policy` HTTP diagnostics & fail-fast, mid-stream drop recovery, persistence TSan crash-safety, 20-cycle RSS ceiling soak (`3.43 MB < 15 MB`), `320x240` to `4K` GUI invariants, CI 3x TSan flake-check + `>= 60%` coverage gate, and `player/`/`demux/`/`network/` deep & fuzz batteries.
- **Week 7.5 (`#140`–`#152` — Open-Source Governance, Legal & v1.0 Showcase):** MIT `LICENSE`, `CODE_OF_CONDUCT.md`, `SECURITY.md`, `CODEOWNERS`, YAML Issue Forms, `CONTRIBUTING.md` overhaul, strict `main`/`develop` Branch Protection Rulesets, `google-*` `clang-tidy` & C++ standards CI gate, Doxygen (`doxygen-awesome-css`) + full product showcase on GitHub Pages, `THIRD_PARTY_LICENSES.md` (FFmpeg LGPL), `PRIVACY.md` (0 telemetry), and IPTV neutral-player disclaimer.
- **Week 8 (`#135`–`#139`, Android NDK `arm64-v8a`):** Hexagonal `IVideoSink`/`IAudioSink` ports (only 14 desktop files in `src/`, 0 in `include/`), Android NDK Conan 2.0 toolchain, `HwAccelMode::MediaCodec`, `Oboe/AAudio` + `EGL/GLES 3.0`, and thin JNI + Jetpack Compose MVP.
