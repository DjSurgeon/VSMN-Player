#!/usr/bin/env python3
"""A/V Lip-Sync & Load Benchmark Suite for 25 IPTV Streams (VSMN-Player)"""

import subprocess
import re
import os
import time
import sys
import json
import urllib.request
import urllib.error

CHANNELS = [
    # 10 Spanish Channels
    {"category": "Spain", "name": "RTVE La 1", "url": "https://rtvelivestream.rtve.es/rtvesec/la1/la1_main_dvr.m3u8"},
    {"category": "Spain", "name": "RTVE La 2", "url": "https://rtvelivestream.rtve.es/rtvesec/la2/la2_main_dvr.m3u8"},
    {"category": "Spain", "name": "RTVE 24h", "url": "https://rtvelivestream.rtve.es/rtvesec/24h/24h_main_dvr.m3u8"},
    {"category": "Spain", "name": "RTVE Teledeporte", "url": "https://rtvelivestream.rtve.es/rtvesec/tdp/tdp_main.m3u8"},
    {"category": "Spain", "name": "RTVE Clan", "url": "https://rtvelivestream.rtve.es/rtvesec/clan/clan_main.m3u8"},
    {"category": "Spain", "name": "TV3 3Cat Live", "url": "https://directes-tv-int.3catdirectes.cat/live-content/beauties-hls/master.m3u8"},
    {"category": "Spain", "name": "Euronews Spanish", "url": "https://euronews-live-spa-es.fast.rakuten.tv/v1/master/0547f18649bd788bec7b67b746e47670f558b6b2/production-LiveChannel-6571/bitok/eyJzdGlkIjoiMDA0YjY0NTMtYjY2MC00ZTZkLTlkNzEtMTk3YTM3ZDZhZWIxIiwibWt0IjoiZXMiLCJjaCI6NjU3MSwicHRmIjoxfQ==/26034/euronews-es.m3u8"},
    {"category": "Spain", "name": "El País TV", "url": "https://d2epgk1fomaa1g.cloudfront.net/v1/master/3722c60a815c199d9c0ef36c5b73da68a62b09d1/cc-9n8y4tw0bk3an/live/fast-channel-el-pais/fast-channel-el-pais.m3u8"},
    {"category": "Spain", "name": "Negocios TV", "url": "https://streaming013.gestec-video.com/hls/negociostv.m3u8"},
    {"category": "Spain", "name": "RNE para todos", "url": "https://rtvelivestream.rtve.es/rtvesec/rne/rne_para_todos_main.m3u8"},

    # 10 International Channels
    {"category": "USA", "name": "Retro TV", "url": "https://lukentvlive.vgcdn.net/v1/master/cef183924f24adfa3d5d7601c3a17769082c0c2b/retro/index.m3u8"},
    {"category": "USA", "name": "Fox News Now", "url": "https://fox-foxnewsnow-vizio.amagi.tv/playlist.m3u8"},
    {"category": "USA", "name": "Heartland", "url": "https://lukentvlive.vgcdn.net/v1/master/cef183924f24adfa3d5d7601c3a17769082c0c2b/heartland/index.m3u8"},
    {"category": "UK", "name": "STV Scotland", "url": "https://csm-e-stv-eb.tls1.yospace.com/csm/live/139900483.m3u8"},
    {"category": "UK", "name": "S4C Wales", "url": "https://live-uk.s4c-cdn.co.uk/out/v1/a0134f1fd5a2461b9422b574566d4442/live_uk.m3u8"},
    {"category": "Italy", "name": "Rai 1", "url": "https://d3k8wzt41aflvx.cloudfront.net/RAI1/Live.m3u8"},
    {"category": "Italy", "name": "Rai 2", "url": "https://d3k8wzt41aflvx.cloudfront.net/RAI2/Live.m3u8"},
    {"category": "Italy", "name": "Rai 3", "url": "https://d3k8wzt41aflvx.cloudfront.net/RAI3/Live.m3u8"},
    {"category": "Germany", "name": "ARTE German", "url": "https://artesimulcast.akamaized.net/hls/live/2030993/artelive_de/index.m3u8"},
    {"category": "Germany", "name": "3sat", "url": "https://zdf-hls-18.akamaized.net/hls/live/2016501/dach/veryhigh/master.m3u8"},

    # 5 Random Channels
    {"category": "Lebanon", "name": "MTV Lebanon", "url": "https://shd-gcp-live.edgenextcdn.net/live/bitmovin-mtv-lebanon/b8ebb2a5affb812f1541712adde10e26/index.m3u8"},
    {"category": "Argentina", "name": "Canal 26", "url": "https://stream-gtlc.telecentro.net.ar/hls/canal26hls/main.m3u8"},
    {"category": "Argentina", "name": "Cine.AR", "url": "https://5fb24b460df87.streamlock.net/live-cont.ar/cinear/playlist.m3u8"},
    {"category": "Peru", "name": "Panamericana", "url": "http://45.171.108.253:8888/PANAMERICANA/index.m3u8"},
    {"category": "VOD", "name": "Mux Test 1080p", "url": "https://test-streams.mux.dev/x36xhzz/x36xhzz.m3u8"}
]

import argparse
PLAYER_BIN = "/workspace/build/src/iptv_player" if os.path.exists("/workspace/build/src/iptv_player") else "./run_player.sh"
DURATION_SEC = 5
HARD_TIMEOUT = 10
os.environ["LD_LIBRARY_PATH"] = os.path.abspath("build/lib") + ":" + os.environ.get("LD_LIBRARY_PATH", "")


def get_vm_rss_mb(pid):
    try:
        with open(f"/proc/{pid}/status", "r") as f:
            for line in f:
                if line.startswith("VmRSS:"):
                    return int(line.split()[1]) / 1024.0
    except (FileNotFoundError, ValueError, IndexError):
        pass
    return None


def probe_url(url):
    req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0 (VSMN-Player/1.0)"})
    try:
        with urllib.request.urlopen(req, timeout=4) as response:
            code = response.getcode()
            content = response.read(1024).decode(errors="replace")
            if "#EXT-X-KEY" in content and "AES-128" in content:
                return "AES-128 DRM Encrypted"
            return f"HTTP {code} OK"
    except urllib.error.HTTPError as e:
        return f"HTTP {e.code}"
    except urllib.error.URLError as e:
        return f"URLError: {e.reason}"
    except Exception as e:
        return str(e)


def parse_playback_records(output):
    """Parse ALL [playback] report lines into a sequence of records:
    {'frames': int, 'fps': float, 'sync_err': int, 'underruns': int}"""
    records = []
    # Match every [playback] line with frames, fps, queue, sync_err, underruns
    playback_matches = re.findall(
        r'\[playback\] Frames:\s*(\d+)\s*\|\s*FPS:\s*([\d.]+)\s*\|\s*(?:Queue:\s*\d+\s*\|\s*)?SyncErr:\s*(-?\d+)ms\s*\|\s*Underruns:\s*(\d+)(?:\s*\|\s*DropB:\s*(\d+))?',
        output
    )
    for m in playback_matches:
        records.append({
            "frames": int(m[0]),
            "fps": float(m[1]),
            "sync_err": int(m[2]),
            "underruns": int(m[3])
        })
    return records


def classify_sla(total_frames, records, url):
    """Implement strict SLA evaluation and return (status, diag, stats)"""
    # Calculate sync error statistics
    sync_errors = [r["sync_err"] for r in records if "sync_err" in r]
    min_sync_ms = min(sync_errors) if sync_errors else 0
    max_abs_sync = max((abs(e) for e in sync_errors), default=0)
    avg_sync_err = sum(sync_errors) / len(sync_errors) if sync_errors else 0.0
    sla_violations = sum(1 for e in sync_errors if abs(e) > 100)

    # Calculate active underruns
    underruns = [r["underruns"] for r in records if "underruns" in r]
    active_underruns = underruns[-1] - underruns[0] if len(underruns) >= 2 else underruns[-1] if underruns else 0

    if total_frames >= 20:
        if max_abs_sync <= 100 and active_underruns == 0:
            status = "PASS"
            diag = f"Perfect Sync (avg {round(avg_sync_err)}ms, max_abs {max_abs_sync}ms, 0 underruns)"
        elif max_abs_sync > 100 and active_underruns == 0:
            status = "SYNC_WARN"
            diag = f"Sync drift (max_abs {max_abs_sync}ms > 100ms SLA, {sla_violations} violations)"
        else:
            status = "SYNC_FAIL"
            diag = f"Audio starvation ({active_underruns} active underruns, max_abs_sync {max_abs_sync}ms)"
    elif total_frames > 0:
        status = "STALL"
        diag = f"Stalled pipeline (only {total_frames} frames in {DURATION_SEC}s)"
    else:
        status = "OFFLINE"
        diag = probe_url(url if url else "")

    stats = {
        "min_sync_ms": min_sync_ms,
        "max_sync_ms": max_abs_sync,
        "max_abs_sync_ms": max_abs_sync,
        "avg_sync_ms": round(avg_sync_err),
        "sla_violations": sla_violations,
        "active_underruns": active_underruns
    }

    return status, diag, stats


def run_benchmark():
    results = []
    print(f"Starting A/V Lip-Sync & Load Benchmark Suite ({len(CHANNELS)} channels)...", flush=True)

    for i, ch in enumerate(CHANNELS, 1):
        name = ch["name"]
        cat = ch["category"]
        url = ch["url"]
        print(f"[{i:02d}/25] Testing {cat} - {name}...", end="", flush=True)

        cmd = [PLAYER_BIN, "--headless", "--duration", str(DURATION_SEC), url]
        start_t = time.time()
        max_rss = 0.0

        try:
            proc = subprocess.Popen(
                cmd,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                preexec_fn=os.setsid
            )

            # Monitor RSS and collect output
            while proc.poll() is None:
                rss = get_vm_rss_mb(proc.pid)
                if rss and rss > max_rss:
                    max_rss = rss
                if time.time() - start_t > HARD_TIMEOUT:
                    proc.kill()
                    break
                time.sleep(0.2)

            stdout, stderr = proc.communicate(timeout=2)
            output = stdout

            # Parse ALL playback records
            records = parse_playback_records(output)
            total_frames = records[-1]["frames"] if records else 0

            # Classify SLA
            status, diag, stats = classify_sla(total_frames, records, url)

            print(f" {status} (Frames: {total_frames}, FPS: {records[-1]['fps'] if records else 0.0:.1f}, "
                  f"Max: {stats['max_sync_ms']}ms, Underruns: {stats['active_underruns']}, "
                  f"RSS: {max_rss:.1f}MB)", flush=True)

            results.append({
                "num": i,
                "category": cat,
                "name": name,
                "url": url,
                "status": status,
                "frames": total_frames,
                "fps": records[-1]["fps"] if records else 0.0,
                "sync_err": stats["max_sync_ms"],
                "max_sync_ms": stats["max_sync_ms"],
                "min_sync_ms": stats["min_sync_ms"],
                "avg_sync_ms": stats["avg_sync_ms"],
                "sla_violations": stats["sla_violations"],
                "active_underruns": stats["active_underruns"],
                "max_rss": max_rss,
                "diag": diag
            })

        except Exception as e:
            print(f" EXCEPTION ({e})", flush=True)
            results.append({
                "num": i,
                "category": cat,
                "name": name,
                "url": url,
                "status": "ERROR",
                "frames": 0,
                "fps": 0.0,
                "sync_err": 0,
                "min_sync_ms": 0,
                "avg_sync_ms": 0,
                "sla_violations": 0,
                "active_underruns": 0,
                "max_rss": 0.0,
                "diag": str(e)
            })

    # ── Compute summary scoreboard ────────────────────────────────────────
    total_tested = len(results)
    pass_count = sum(1 for r in results if r["status"] == "PASS")
    sync_warn_count = sum(1 for r in results if r["status"] == "SYNC_WARN")
    stall_offline_count = sum(1 for r in results if r["status"] in ("STALL", "OFFLINE"))

    # ── Write markdown report to stdout ─────────────────────────────────────
    print("\n" + "=" * 80)
    print("## Benchmark Results (25 Streams - A/V Lip-Sync & Load)")
    print("=" * 80)
    summary_header = (
        f"### Summary Scoreboard: "
        f"Total={total_tested} PASS={pass_count} SYNC_WARN={sync_warn_count} "
        f"STALL/OFFLINE={stall_offline_count}"
    )
    print(summary_header)

    header = "| # | Category | Channel | Status | Frames | FPS | Avg Sync | Max Sync | Active Underruns | Peak RSS | Diagnostic |"
    sep = "|---|---|---|---|---|---|---|---|---|---|---|"
    print(header)
    print(sep)
    for r in results:
        status_icon = "✅" if r["status"] == "PASS" else ("⚠️" if r["status"] == "SYNC_WARN" else ("❌" if r["status"] == "SYNC_FAIL" else "❓"))
        fps_str = f"{r['fps']:.1f}" if r["frames"] > 0 else "-"
        sync_str = f"{r['avg_sync_ms']}ms (max {r['max_sync_ms']}ms)" if r["frames"] > 0 else "-"
        underrun_str = f"{r['active_underruns']}" if r["frames"] > 0 else "-"
        rss_str = f"{r['max_rss']:.1f} MB" if r["max_rss"] > 0 else "-"
        print(f"| {r['num']} | {r['category']} | {r['name']} | {status_icon} {r['status']} | "
               f"{r['frames']} | {fps_str} | {sync_str} | {underrun_str} | {rss_str} | {r['diag']} |")

    # ── Save structured report to reports/benchmark_sync_telemetry.md ─────
    report_path = "reports/benchmark_sync_telemetry.md"
    os.makedirs("reports", exist_ok=True)

    lines = []
    lines.append("# VSMN-Player A/V Lip-Sync & Load Benchmark Report")
    lines.append("")
    lines.append("## Summary Scoreboard")
    lines.append(f"- **Total Tested:** {total_tested}")
    lines.append(f"- **PASS (within SLA):** {pass_count}")
    lines.append(f"- **SYNC_WARN (drift > 100ms):** {sync_warn_count}")
    lines.append(f"- **STALL/OFFLINE/DRM:** {stall_offline_count}")
    lines.append("")
    lines.append("## Detailed Per-Channel Results")
    lines.append("")
    lines.append("| # | Category | Channel | Status | Frames | FPS | Avg Sync | Max Sync | Active Underruns | Peak RSS | Diagnostic |")
    lines.append("|---|---|---|---|---|---|---|---|---|---|---|---|")
    for r in results:
        status_label = r["status"]
        if status_label == "PASS":
            status_display = "PASS"
        elif status_label == "SYNC_WARN":
            status_display = "SYNC_WARN"
        elif status_label == "SYNC_FAIL":
            status_display = "SYNC_FAIL"
        elif status_label == "STALL":
            status_display = "STALL"
        elif status_label == "OFFLINE":
            status_display = "OFFLINE"
        else:
            status_display = "ERROR"

        fps_val = f"{r['fps']:.1f}" if r["frames"] > 0 else "-"
        sync_avg = r["avg_sync_ms"]
        sync_max = r["max_sync_ms"]
        underrun = r["active_underruns"]
        rss_val = f"{r['max_rss']:.1f} MB" if r["max_rss"] > 0 else "-"

        lines.append(
            f"| {r['num']} | {r['category']} | {r['name']} | {status_label} | "
            f"{r['frames']} | {fps_val} | {sync_avg}ms | {sync_max}ms | {underrun} | {rss_val} | {r['diag']} |"
        )
    lines.append("")
    lines.append("## Sync Error Statistics")
    for r in results:
        if r["frames"] > 0:
            lines.append(
                f"- **{r['name']}**: min={r['min_sync_ms']}ms, max={r['max_sync_ms']}ms, "
                f"avg={r['avg_sync_ms']}ms, violations={r['sla_violations']}, "
                f"active_underruns={r['active_underruns']}"
            )
    lines.append("")
    lines.append("## SLA Threshold Configuration")
    lines.append(f"- **SLA Tolerance:** |SyncErr| <= 100ms (kDefaultToleranceMs)")
    lines.append(f"- **Minimum Frames for SLA:** 20 frames over {DURATION_SEC}s run")
    lines.append(f"- **Underrun SLA:** active_underruns == 0 after initial pre-buffering")
    lines.append("")
    lines.append("## Channel Matrix")
    lines.append("| Category | Count |")
    lines.append("|---|---|")
    cat_counts = {}
    for ch in CHANNELS:
        cat = ch["category"]
        cat_counts[cat] = cat_counts.get(cat, 0) + 1
    for cat, count in sorted(cat_counts.items()):
        lines.append(f"| {cat} | {count} |")

    with open(report_path, "w") as f:
        f.write("\n".join(lines))

    print(f"\nReport saved to {report_path}", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="VSMN-Player A/V Lip-Sync & Soak Benchmark")
    parser.add_argument("--duration", type=int, default=DURATION_SEC, help="Seconds per channel")
    parser.add_argument("--limit", type=int, default=len(CHANNELS), help="Max channels to test")
    args = parser.parse_args()
    DURATION_SEC = args.duration
    CHANNELS[:] = CHANNELS[:args.limit]
    run_benchmark()