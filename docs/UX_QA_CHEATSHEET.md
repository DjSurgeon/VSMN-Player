# UX/UI QA Cheatsheet

## 1. Título y Arranque Rápido

- Modo ventana con Dear ImGui: `./run_player.sh "<URL>"`
- Modo headless / soak: `./run_player.sh "<URL>" --headless --duration 30`
- Gate sanitizers local: `./scripts/test-sanitizers.sh --asan` y `./scripts/test-sanitizers.sh --all`

## 2. Matriz de Canales y Streams de Prueba (Copiar y Pegar)

- Stream HLS Muxed (ej. RTVE La 1): `./run_player.sh "https://rtvelivestream.rtve.es/rtvesec/la1/la1_main_dvr.m3u8"`
- Stream HLS Demuxed `#EXT-X-MEDIA:TYPE=AUDIO` + ID3v2/ADTS (ej. TV3): `./run_player.sh "https://directes-tv-es.ccma.cat/live-origin/tv3-hls/master.m3u8"`
- Stream con Pipe Headers (`|User-Agent=|Referer=`): `./run_player.sh "https://example.com/live.m3u8|User-Agent=VLC/3.0|Referer=https://example.com/"`
- Servidor Mock Local para errores HTTP (`403`, `404`, `500`, timeout): comando `python3 -c "..."` en puerto `18080` devolviendo `/403.m3u8` (403), `/404.m3u8` (404), `/500.m3u8` (500).

## 3. Escenarios Multi-Usuario (Personas QA)

- **Usuario Casual:** Play/Pause/Stop, slider de volumen `0–100%`, botón `Mute`/`Unmute` (verificar restauración del último volumen > 0 y fallback a `100%` desde `0%`).
- **Usuario Avanzado (Power User):** Filtro instantáneo en lista de canales (`ImGuiListClipper` 5,000+ canales), submit de URL con `Enter` o botón `Load`, preservación de `|User-Agent=|Referer=`.
- **Usuario Chaos / Estrés:** Redimensionar ventana (`320x240`, `800x600`, `1280x720`, `1920x1080`, `4K`), zapping rápido `A -> B -> C` (< 200ms), clic repetido en el mismo canal activo (debe ser no-op), desconexión/reconexión de red.

## 4. Matriz Exhaustiva de Errores (Todos los Errores Visibles al Usuario)

| Caso | Entrada/Acción | Resultado Esperado en UI | PASS/FAIL |
|------|----------------|--------------------------|-----------|
| URL vacía (`""`) / solo espacios (`"   "`) | → Error rojo inline `"Playlist URL cannot be empty"`. |
| Esquema no soportado (`ftp://...`, `file:///etc/passwd`) | → Error rojo inline `"URL must start with http:// or https://"`. |
| Host vacío (`https://`, `http://|User-Agent=foo`) | → Error rojo inline `"URL must include a valid host"`. |
| Inyección CRLF (`\r`/`\n`) | → Error rojo inline `"URL must not contain line breaks"`. |
| `HTTP 403 Forbidden` / `HTTP 404` / `HTTP 500` / DNS / Timeout | → Toast flotante no bloqueante arriba-derecha del vídeo, botón `X` (dismiss sin reabrir mismo error), auto-dismiss a los 5s, reaparición si llega un error distinto. |

## 5. Checklist Final de Sign-Off UX/UI (Antes de Merge a `main`)

- [ ] Layout sin solapamientos en `800x600`, `1280x720`, `1920x1080`.
- [ ] Telemetría en vivo legible: `FPS`, semáforo `SyncErr` (`<= 40ms` verde, `41..120ms` amarillo, `> 120ms` rojo), `Underruns`, `DropB` (`B`/`KB`/`MB`), `Bitrate` (`kbps`/`Mbps`), `Codecs`.
- [ ] Audio/Vídeo sincronizados (`|SyncErr| <= 40ms`, `0` underruns).
- [ ] Cierre limpio por botón `Stop`, cierre de ventana (`X`) y `Ctrl+C` (exit 0, sin procesos colgados).

---

## Actualización UX (28/12/2026 — `#103`, `#104`, `#105`)

- **HUD de telemetría opcional (`--debug`, `#105`):**
  - Modo limpio por defecto (sin ventana Debug): `./run_player.sh "<url>"`
  - Modo diagnóstico con telemetría en vivo (FPS, SyncErr, Underruns, codecs): `./run_player.sh "<url>" --debug`
- **Ciclo `Play → Stop → Play` (`#104`):** Verificado que pulsar `Play` después de `Stop` transiciona correctamente a `Playing` sin quedarse colgado.
- **Suite de regresión automatizada (`#103`):** `ctest -R UxControlsRegressionTest` + `./scripts/test-sanitizers.sh --all` (**307/307 PASS** en ASan/LSan).

---

## Actualización UX (29/12/2026 — `#106`–`#112`)

- **Listas `.m3u` reales (local + HTTP, `#107`–`#108`):** `./run_player.sh data/iptv-lists/free-tv/playlist.m3u8` carga 2,041 canales zero-copy sin re-parsear en zapping.
- **Panel lateral plegable (`#106`):** Botón `Channels` en barra inferior alterna el panel lateral y expande el vídeo a ancho completo.
- **Fullscreen + auto-hide 3s (`#109`):** `F` o doble clic en vídeo alternan fullscreen (`Esc` sale); controles inferiores se ocultan tras 3s sin mover el ratón.
- **Atajos globales (`#110`):** `Space` (Play/Pause), `M` (Mute/Unmute), `Up`/`Down` (Volumen ±5%), `PgUp`/`PgDn` (Canal siguiente/anterior circular), desactivados automáticamente al escribir en inputs.
- **Pestañas `All` / `Groups` / `Favorites` + persistencia (`#111`–`#112`):** Botón `*`/`o` por canal guardado atómicamente en `~/.config/vsmn-player/favorites.json` (**328/328 PASS** en ASan/LSan).

---

## Actualización UX (31/12/2026 — Week 6 Completa `#113`–`#125`)

- **Sesión persistente y configuración extensible (`#113`):** `~/.config/vsmn-player/config.json` (`schema_version=1`, MRU `<= 10`, arranque sin argumentos `./run_player.sh` restaurando última sesión).
- **Selectores Quality & Audio (`#114`):** Dropdowns HLS (`Auto`/`1080p`/`720p`) y pista de audio en barra de controles.
- **Buffering spinner + `Reconnect` (`#115`):** Overlay no bloqueante durante `Loading`/stall y botón `Reconnect` tras `Error` o `>= 4s` sin frames.
- **Splitter redimensionable + auto-scroll (`#116`):** Ancho de panel lateral arrastrable (`[200, 500]px`, persistido en `config.json`) y centrado automático al canal activo.
- **Ficheros `.m3u`/`.m3u8` locales + `Refresh` (`#117`):** Validación de ruta local legible y botón `Refresh` junto a `Load`.
- **OSD 1.5s + Dark/Light Theme (`#118`):** Badge translúcido con fade-out en shortcuts (`Volume`/`Muted`/`CH:`) y botón `Theme` persistido en `config.json`.
- **Arquitectura `AppHost` sin parpadeo (`#120`–`#121`):** Ventana GLFW + `GuiSession` persistentes entre cambios de canal y `Play -> Stop -> Play`.
- **Hardware Probe + NV12 Zero-Copy + Auditoría Lock-Free (`#122`–`#124`):** Fallback CPU silencioso (`AVHWDeviceContext`), `NV12` 4K (`9.4 ns/frame` vs `1.69 ms/frame` CPU copy en `reports/benchmark_nv12_4k.md`) y `0 std::mutex` en hot paths (`reports/audit_lockfree_hotpaths.md`).
- **Soak Test Headless 5 min (`#125`):**
  - **RTVE La 1 (`la1_main_dvr.m3u8`):** `300s`, `7,591` frames, `25.32 FPS` (`25.1`–`25.4`), `|SyncErr|` avg `20.1ms` / max `21ms`, `0` underruns, `0` DropB (**PASS**).
  - **Free-TV `.m3u8` (`2,041` canales):** Carga zero-copy instantánea (**PASS**).
  - **Hallazgo QA (registrado en Week 7):** Streams caídos/geo-bloqueados esperan en silencio sin log de código HTTP en `stderr`.
