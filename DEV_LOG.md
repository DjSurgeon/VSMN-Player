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