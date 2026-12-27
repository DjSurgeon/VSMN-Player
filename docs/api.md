# 📚 API Reference

*(This page is a placeholder for the automated Doxygen API reference)*

Our source code is meticulously documented using the **Doxygen** standard format (`/** ... */`), following the Google C++ Style Guide rules.

### Automation Plan

In the future, we will integrate `breathe` or `moxygen` into MkDocs to automatically extract the Doxygen comments from headers like `http_response.hpp`, `http_client.hpp`, and `iptv/decoder/*.hpp` and render them seamlessly here.

### Public Concrete API Surface (`include/iptv/`)

Following strict YAGNI, single-implementation virtual interfaces were removed in favor of concrete, testable classes:

| Subsystem | Header Directory | Concrete Classes |
|-----------|------------------|------------------|
| **Network** | `include/iptv/network/` | `HttpClient`, `HttpResponse`, `NetworkConfig`, `IHttpClient` (mockable boundary) |
| **Manifest** | `include/iptv/manifest/` | `Playlist`, `HlsParser`, `AudioRenditionRef`, `VariantStreamRef` |
| **Demux** | `include/iptv/demux/` | `TsDemuxer` |
| **Decoder** | `include/iptv/decoder/` | `FFmpegDecoder`, `FFmpegAudioDecoder`, `PtsFrameBuffer` |
| **Renderer** | `include/iptv/renderer/` | `OpenGLRenderer`, `SdlAudioRenderer`, `AudioRingBuffer`, `ClockPacer` |
| **Player** | `include/iptv/player/` | `PlaybackOrchestrator`, `PlayerPipeline` |

| **GUI (`iptv::gui`)** | `player_state.hpp`, `channel_list_state.hpp`, `ui_commands.hpp`, `imgui_overlay.hpp`, `gui_layout.hpp`, `channel_list_panel.hpp`, `playback_controls_bar.hpp`, `playlist_url_input.hpp`, `channel_switch_controller.hpp`, `telemetry_status_bar.hpp`, `error_notification.hpp`, `ui_command_dispatcher.hpp` | Headless-testable Dear ImGui 1.91.5 GUI overlay, controls, zapping & live telemetry (100% English Doxygen) |
### Example: Decoder Error Handling

Our API is designed to be highly self-descriptive and explicit. For example, `DecoderException` and the `DecoderError` enum clearly type all failure states across the decoding plane:

```cpp
/**
 * @brief Represents specific errors that can occur during decoding.
 */
enum class DecoderError {
    CodecNotFound,        ///< The requested codec could not be found or loaded.
    AllocationFailed,     ///< Memory allocation failed during decoder initialization or operation.
    // ...
};
```

### Example: Zero-Copy `HttpResponse` Payload

`HttpResponse` disables copying at the compiler level to enforce Zero-Copy:

```cpp
/**
 * @brief Represents the outcome of an HTTP request with strict move-only semantics.
 *
 * Enforces Zero-Copy architecture by deleting copy operations. It uses an explicit
 * pre-allocation model for the binary payload to avoid reallocations during large
 * MPEG-TS segment downloads.
 */
class HttpResponse {
 public:
  // No copies allowed to enforce move-only semantics
  HttpResponse(const HttpResponse&) = delete;
  HttpResponse& operator=(const HttpResponse&) = delete;
  
  // ...
};
```
