# VSMN-Player: High-Performance C++20 IPTV Engine

Welcome to the technical documentation of **VSMN-Player**, a next-generation IPTV streaming engine built entirely in Modern C++20.

## 🚀 Mission Statement

Our goal is to build an industrial-grade, zero-copy video streaming pipeline capable of handling massive HLS/MPEG-TS manifests with zero dropped frames. This engine is built from the ground up for maximum performance, deterministic memory management, and rigorous thread safety.

## 🔑 Key Architectural Pillars

* **Zero-Copy Native:** Elimination of unnecessary memory allocations from network socket to OpenGL/SDL2 renderers.
* **Bounded RSS Backpressure:** Bounded `ConcurrentQueue` and `PtsFrameBuffer` keep Peak RSS under ~155 MB on 1080p live streams.
* **HLS Demuxed Audio & Pipe Headers:** RFC 8216 `#EXT-X-MEDIA:TYPE=AUDIO` (ID3v2/ADTS) parallel downloads and `|User-Agent=|Referer=` with CRLF sanitization.
* **Thread-Safety & Chaos Hardening:** Validated by 328/328 GTest checks, ThreadSanitizer (TSan), and a 15-minute Chaos Soak (`268/268` passed, `0` crashes/hangs).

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
