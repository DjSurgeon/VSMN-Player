# Active Repo Coverage Gap & Android Portability Audit (Phase 0)

## 1. Per-Module Source vs. Unit Test Inventory

| Module | Source Files | Source LOC | Test Files | `TEST()` Cases | Priority for 500+ Gate |
| :--- | :---: | :---: | :---: | :---: | :--- |
| `network/` | 5 | 443 | 7 | 22 | HIGH |
| `hls/` | 0 | 0 | 0 | 0 | HIGH |
| `demux/` | 1 | 226 | 1 | 9 | HIGH |
| `decoder/` | 5 | 795 | 10 | 61 | MEDIUM |
| `renderer/` | 6 | 1111 | 11 | 100 | MEDIUM |
| `player/` | 7 | 1157 | 6 | 7 | HIGH |
| `gui/` | 17 | 1993 | 18 | 85 | MEDIUM |

## 2. Android NDK Portability Blockers (Desktop-Only Includes)

Total files with desktop-only headers: **14** (rest of `iptv_core` is 100% NDK-portable C++20).

| File | Desktop Dependencies | Android Replacement |
| :--- | :--- | :--- |
| `src/gui/channel_list_panel.cpp` | ImGui | Jetpack Compose + JNI (or ImGui Touch) |
| `src/gui/error_notification.cpp` | ImGui | Jetpack Compose + JNI (or ImGui Touch) |
| `src/gui/gui_session.cpp` | ImGui | Jetpack Compose + JNI (or ImGui Touch) |
| `src/gui/imgui_overlay.cpp` | OpenGL/GLEW, ImGui | ANativeWindow + OpenGL ES 3.0 |
| `src/gui/loading_overlay.cpp` | ImGui | Jetpack Compose + JNI (or ImGui Touch) |
| `src/gui/osd_overlay.cpp` | ImGui | Jetpack Compose + JNI (or ImGui Touch) |
| `src/gui/playback_controls_bar.cpp` | ImGui | Jetpack Compose + JNI (or ImGui Touch) |
| `src/gui/playlist_url_input.cpp` | ImGui | Jetpack Compose + JNI (or ImGui Touch) |
| `src/gui/telemetry_status_bar.cpp` | ImGui | Jetpack Compose + JNI (or ImGui Touch) |
| `src/renderer/internal/sdl_audio_init.hpp` | SDL2 | Oboe / AAudio |
| `src/renderer/opengl_renderer.cpp` | GLFW, OpenGL/GLEW | ANativeWindow + OpenGL ES 3.0 |
| `src/renderer/sdl_audio_renderer.cpp` | SDL2 | Oboe / AAudio |
| `src/renderer/shader_program.cpp` | OpenGL/GLEW | ANativeWindow + OpenGL ES 3.0 |
| `src/renderer/yuv_texture_manager.cpp` | OpenGL/GLEW | ANativeWindow + OpenGL ES 3.0 |

## 3. Reference E2E Specs Discovered in `references/iptvnator` (73 files)

Key high-signal test categories mapped to Week 7 (`#126`–`#131`, target `356 -> 500+` tests):
- **Backend/Red (+60):** `download-reliability.e2e.ts`, `embedded-mpv-series-stream-drop.e2e.ts`, `dash-clearkey.e2e.ts` -> `#126`, `#127`, TS/H.264/PTS fuzz battery.
- **Memoria/Persistencia (+44):** `database-worker-post-gc.e2e.ts`, `data-dir-reaper.e2e.ts`, `backup-roundtrip.e2e.ts`, `legacy-playlist-migration.e2e.ts` -> `#128`, `#129`, `#131`.
- **Frontend/GUI (+40):** `live-sidebar-collapse.e2e.ts`, `m3u-group-management.e2e.ts`, `favorites-conflict.e2e.ts`, `keyboard-focus-ring.e2e.ts`, `os-color-scheme.e2e.ts` -> `#130`.
