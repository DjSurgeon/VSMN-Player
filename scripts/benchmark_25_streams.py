#!/usr/bin/env python3
"""Automated Benchmark Suite for 25 IPTV Streams (10 ES, 10 INT, 5 Random)"""

import subprocess
import re
import os
import time
import sys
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

PLAYER_BIN = "./run_player.sh"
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
                return f"AES-128 DRM Encrypted"
            return f"HTTP {code} OK"
    except urllib.error.HTTPError as e:
        return f"HTTP {e.code}"
    except urllib.error.URLError as e:
        return f"URLError: {e.reason}"
    except Exception as e:
        return str(e)


def run_benchmark():
    results = []
    print(f"Starting 25-Channel IPTV Benchmark Suite ({len(CHANNELS)} channels)...", flush=True)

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

            # Monitor RSS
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

            # Parse metrics
            # [playback] Frames: 83 | FPS: 30.5 | Queue: 0 | SyncErr: 2ms | Underruns: 7
            frames = 0
            fps = 0.0
            sync_err = 0
            underruns = 0

            shutdown_m = re.search(r'Total frames rendered:\s*(\d+)', output)
            if shutdown_m:
                frames = int(shutdown_m.group(1))

            pb_matches = re.findall(
                r'Frames:\s*(\d+)\s*\|\s*FPS:\s*([\d.]+)\s*\|\s*Queue:\s*\d+\s*\|\s*SyncErr:\s*(-?\d+)ms\s*\|\s*Underruns:\s*(\d+)',
                output
            )
            if pb_matches:
                last_pb = pb_matches[-1]
                fps = float(last_pb[1])
                sync_err = int(last_pb[2])
                underruns = int(last_pb[3])

            if frames > 15:
                status = "PASS"
                diag = "Smooth"
            elif frames > 0:
                status = "WARN"
                diag = f"Low frames ({frames})"
            else:
                status = "FAIL"
                diag = probe_url(url)

            print(f" {status} (Frames: {frames}, FPS: {fps:.1f}, SyncErr: {sync_err}ms, RSS: {max_rss:.1f}MB)", flush=True)

            results.append({
                "num": i,
                "category": cat,
                "name": name,
                "url": url,
                "status": status,
                "frames": frames,
                "fps": fps,
                "sync_err": sync_err,
                "underruns": underruns,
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
                "underruns": 0,
                "max_rss": 0.0,
                "diag": str(e)
            })

    # Output Markdown Report
    print("\n" + "="*80)
    print("## Benchmark Results (25 Streams)")
    print("="*80)
    header = "| # | Category | Channel | Status | Frames | FPS | SyncErr | Underruns | Peak RSS | Diagnostic |"
    sep = "|---|---|---|---|---|---|---|---|---|---|"
    print(header)
    print(sep)
    for r in results:
        status_icon = "✅" if r["status"] == "PASS" else ("⚠️" if r["status"] == "WARN" else "❌")
        sync_str = f"{r['sync_err']}ms" if r["frames"] > 0 else "-"
        fps_str = f"{r['fps']:.1f}" if r["frames"] > 0 else "-"
        print(f"| {r['num']} | {r['category']} | {r['name']} | {status_icon} {r['status']} | {r['frames']} | {fps_str} | {sync_str} | {r['underruns']} | {r['max_rss']:.1f} MB | {r['diag']} |")

if __name__ == "__main__":
    run_benchmark()
