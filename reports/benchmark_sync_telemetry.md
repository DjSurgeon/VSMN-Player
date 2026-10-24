# VSMN-Player A/V Lip-Sync & Load Benchmark Report

## Summary Scoreboard
- **Total Tested:** 25
- **PASS (within SLA):** 13
- **SYNC_WARN (drift > 100ms):** 0
- **STALL/OFFLINE/DRM:** 8

## Detailed Per-Channel Results

| # | Category | Channel | Status | Frames | FPS | Avg Sync | Max Sync | Active Underruns | Peak RSS | Diagnostic |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | Spain | RTVE La 1 | PASS | 103 | 25.3 | -18ms | 22ms | 0 | 611.2 MB | Perfect Sync (avg -18ms, max_abs 22ms, 0 underruns) |
| 2 | Spain | RTVE La 2 | PASS | 104 | 25.4 | -19ms | 21ms | 0 | 662.4 MB | Perfect Sync (avg -19ms, max_abs 21ms, 0 underruns) |
| 3 | Spain | RTVE 24h | PASS | 104 | 25.4 | -19ms | 22ms | 0 | 595.4 MB | Perfect Sync (avg -19ms, max_abs 22ms, 0 underruns) |
| 4 | Spain | RTVE Teledeporte | PASS | 104 | 25.3 | -19ms | 21ms | 0 | 146.3 MB | Perfect Sync (avg -19ms, max_abs 21ms, 0 underruns) |
| 5 | Spain | RTVE Clan | PASS | 104 | 25.3 | -18ms | 21ms | 0 | 145.0 MB | Perfect Sync (avg -18ms, max_abs 21ms, 0 underruns) |
| 6 | Spain | TV3 3Cat Live | PASS | 96 | 25.4 | -15ms | 22ms | 0 | 832.3 MB | Perfect Sync (avg -15ms, max_abs 22ms, 0 underruns) |
| 7 | Spain | Euronews Spanish | PASS | 104 | 25.4 | -19ms | 21ms | 0 | 142.8 MB | Perfect Sync (avg -19ms, max_abs 21ms, 0 underruns) |
| 8 | Spain | El País TV | PASS | 74 | 25.3 | -15ms | 22ms | 0 | 206.5 MB | Perfect Sync (avg -15ms, max_abs 22ms, 0 underruns) |
| 9 | Spain | Negocios TV | PASS | 100 | 25.4 | -16ms | 22ms | 0 | 166.3 MB | Perfect Sync (avg -16ms, max_abs 22ms, 0 underruns) |
| 10 | Spain | RNE para todos | PASS | 102 | 25.4 | -17ms | 21ms | 0 | 145.6 MB | Perfect Sync (avg -17ms, max_abs 21ms, 0 underruns) |
| 11 | USA | Retro TV | OFFLINE | 0 | - | 0ms | 0ms | 0 | 24.4 MB | HTTP 403 |
| 12 | USA | Fox News Now | PASS | 93 | 30.4 | -21ms | 22ms | 0 | 100.5 MB | Perfect Sync (avg -21ms, max_abs 22ms, 0 underruns) |
| 13 | USA | Heartland | OFFLINE | 0 | - | 0ms | 0ms | 0 | 24.2 MB | HTTP 403 |
| 14 | UK | STV Scotland | OFFLINE | 0 | - | 0ms | 0ms | 0 | 24.6 MB | HTTP 400 |
| 15 | UK | S4C Wales | OFFLINE | 0 | - | 0ms | 0ms | 0 | 24.3 MB | HTTP 200 OK |
| 16 | Italy | Rai 1 | SYNC_FAIL | 103 | 25.0 | 0ms | 0ms | 73 | 159.8 MB | Audio starvation (73 active underruns, max_abs_sync 0ms) |
| 17 | Italy | Rai 2 | SYNC_FAIL | 103 | 25.0 | 0ms | 0ms | 74 | 158.5 MB | Audio starvation (74 active underruns, max_abs_sync 0ms) |
| 18 | Italy | Rai 3 | SYNC_FAIL | 103 | 25.0 | 0ms | 0ms | 73 | 164.3 MB | Audio starvation (73 active underruns, max_abs_sync 0ms) |
| 19 | Germany | ARTE German | OFFLINE | 0 | - | 0ms | 0ms | 0 | 24.5 MB | HTTP 403 |
| 20 | Germany | 3sat | OFFLINE | 0 | - | 0ms | 0ms | 0 | 24.4 MB | HTTP 403 |
| 21 | Lebanon | MTV Lebanon | SYNC_FAIL | 102 | 25.0 | 0ms | 0ms | 73 | 306.7 MB | Audio starvation (73 active underruns, max_abs_sync 0ms) |
| 22 | Argentina | Canal 26 | OFFLINE | 0 | - | 0ms | 0ms | 0 | 27.0 MB | HTTP 200 OK |
| 23 | Argentina | Cine.AR | OFFLINE | 0 | - | 0ms | 0ms | 0 | 24.5 MB | URLError: [SSL: CERTIFICATE_VERIFY_FAILED] certificate verify failed: Hostname mismatch, certificate is not valid for '5fb24b460df87.streamlock.net'. (_ssl.c:1007) |
| 24 | Peru | Panamericana | PASS | 46 | 30.2 | -18ms | 20ms | 0 | 275.3 MB | Perfect Sync (avg -18ms, max_abs 20ms, 0 underruns) |
| 25 | VOD | Mux Test 1080p | PASS | 123 | 30.4 | -18ms | 23ms | 0 | 224.4 MB | Perfect Sync (avg -18ms, max_abs 23ms, 0 underruns) |

## Sync Error Statistics
- **RTVE La 1**: min=-22ms, max=22ms, avg=-18ms, violations=0, active_underruns=0
- **RTVE La 2**: min=-21ms, max=21ms, avg=-19ms, violations=0, active_underruns=0
- **RTVE 24h**: min=-22ms, max=22ms, avg=-19ms, violations=0, active_underruns=0
- **RTVE Teledeporte**: min=-21ms, max=21ms, avg=-19ms, violations=0, active_underruns=0
- **RTVE Clan**: min=-21ms, max=21ms, avg=-18ms, violations=0, active_underruns=0
- **TV3 3Cat Live**: min=-22ms, max=22ms, avg=-15ms, violations=0, active_underruns=0
- **Euronews Spanish**: min=-21ms, max=21ms, avg=-19ms, violations=0, active_underruns=0
- **El País TV**: min=-22ms, max=22ms, avg=-15ms, violations=0, active_underruns=0
- **Negocios TV**: min=-22ms, max=22ms, avg=-16ms, violations=0, active_underruns=0
- **RNE para todos**: min=-21ms, max=21ms, avg=-17ms, violations=0, active_underruns=0
- **Fox News Now**: min=-22ms, max=22ms, avg=-21ms, violations=0, active_underruns=0
- **Rai 1**: min=0ms, max=0ms, avg=0ms, violations=0, active_underruns=73
- **Rai 2**: min=0ms, max=0ms, avg=0ms, violations=0, active_underruns=74
- **Rai 3**: min=0ms, max=0ms, avg=0ms, violations=0, active_underruns=73
- **MTV Lebanon**: min=0ms, max=0ms, avg=0ms, violations=0, active_underruns=73
- **Panamericana**: min=-20ms, max=20ms, avg=-18ms, violations=0, active_underruns=0
- **Mux Test 1080p**: min=-23ms, max=23ms, avg=-18ms, violations=0, active_underruns=0

## SLA Threshold Configuration
- **SLA Tolerance:** |SyncErr| <= 100ms (kDefaultToleranceMs)
- **Minimum Frames for SLA:** 20 frames over 5s run
- **Underrun SLA:** active_underruns == 0 after initial pre-buffering

## Channel Matrix
| Category | Count |
|---|---|
| Argentina | 2 |
| Germany | 2 |
| Italy | 3 |
| Lebanon | 1 |
| Peru | 1 |
| Spain | 10 |
| UK | 2 |
| USA | 3 |
| VOD | 1 |