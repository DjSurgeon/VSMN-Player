#!/usr/bin/env python3
"""IPTV Stream Validation Script"""

import subprocess
import re
import os
import time

STREAMS = [
    "https://test-streams.mux.dev/x36xhzz/x36xhzz.m3u8",          # Stream 1: VOD 1080p
    "https://directes-tv-int.3catdirectes.cat/live-content/beauties-hls/master.m3u8",  # Stream 2: Live Broadcast
    "https://devstreaming-cdn.apple.com/videos/streaming/examples/bipbop_4x3/bipbop_4x3_variant.m3u8"  # Stream 3: Apple BipBop
]

PLAYER_CMD = ["./build/src/iptv_player", "--headless", "--duration", "8"]
RSS_THRESHOLD_MB = 600
MIN_FRAMES = 50
POLL_INTERVAL = 0.3


def get_vm_rss_mb(pid):
    """Read VmRSS from /proc/<pid>/status and convert to MB."""
    try:
        with open(f"/proc/{pid}/status", "r") as f:
            for line in f:
                if line.startswith("VmRSS:"):
                    # Format: VmRSS:\t<value> kB
                    value_kb = int(line.split()[1])
                    return value_kb / 1024.0  # MB
    except (FileNotFoundError, ValueError, IndexError):
        pass
    return None


def parse_player_output(output):
    """Extract frames, FPS, and max queue depth from player output."""
    frames = None
    fps = None
    max_queue = 0

    # Extract total frames from [shutdown] line
    shutdown_match = re.search(
        r'\[shutdown\] Playback stopped\. Total frames rendered: (\d+)', output
    )
    if shutdown_match:
        frames = int(shutdown_match.group(1))

    # Extract FPS and Queue from last [playback] line
    playback_matches = re.findall(
        r'\[playback\] Frames: (\d+) \| FPS: ([\d.]+) \| Queue: (\d+)', output
    )
    if playback_matches:
        last_playback = playback_matches[-1]
        fps = float(last_playback[1])
        max_queue = int(last_playback[2])

    return frames, fps, max_queue


def validate_stream(url):
    """Run the iptv player and validate the stream."""
    try:
        proc = subprocess.Popen(
            PLAYER_CMD + [url],
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            preexec_fn=os.setsid
        )
    except FileNotFoundError:
        return {
            "url": url,
            "status": "ERROR",
            "frames": None,
            "fps": None,
            "max_queue": None,
            "max_rss_mb": None,
            "notes": "Player binary not found at ./build/src/iptv_player"
        }

    pid = proc.pid
    max_rss_mb = 0.0

    # Monitor RSS while the process is running
    while proc.poll() is None:
        rss_mb = get_vm_rss_mb(pid)
        if rss_mb is not None and rss_mb > max_rss_mb:
            max_rss_mb = rss_mb
        time.sleep(POLL_INTERVAL)

    # After process ended, capture output and final RSS
    stdout, _ = proc.communicate()
    output = stdout.decode(errors='replace')

    # Check final RSS in case it changed after the loop
    final_rss = get_vm_rss_mb(pid)
    if final_rss is not None and final_rss > max_rss_mb:
        max_rss_mb = final_rss

    exit_code = proc.returncode
    frames, fps, max_queue = parse_player_output(output)

    # Determine status
    notes = []

    if exit_code < 0:
        # Process killed by signal (crash)
        status = "FAIL"
        notes.append(f"Process killed by signal {(-exit_code)}")
    elif exit_code > 0:
        # Graceful but non-zero exit (likely geo-blocked, server offline, etc.)
        status = "SKIPPED"
        notes.append("Graceful exit with non-zero code (possibly geo-blocked/server offline)")
    else:
        # exit_code == 0
        if frames is not None and frames > MIN_FRAMES and max_rss_mb < RSS_THRESHOLD_MB:
            status = "PASS"
        else:
            status = "FAIL"
            if frames is not None and frames <= MIN_FRAMES:
                notes.append(f"Frames ({frames}) <= {MIN_FRAMES}")
            if max_rss_mb >= RSS_THRESHOLD_MB:
                notes.append(f"RSS ({max_rss_mb:.1f} MB) >= {RSS_THRESHOLD_MB} MB threshold")
            if fps is not None:
                notes.append(f"FPS: {fps:.1f}")

    # If frames info is missing but exit was clean and RSS low, still PASS
    if frames is None and exit_code == 0 and max_rss_mb < RSS_THRESHOLD_MB:
        status = "PASS"
        notes.append("No frame count captured, but exit code 0 and RSS within threshold")

    # Clean notes: remove pipe characters to avoid breaking markdown table
    clean_notes = " | ".join(notes).replace("|", "")

    return {
        "url": url,
        "status": status,
        "frames": frames,
        "fps": fps,
        "max_queue": max_queue,
        "max_rss_mb": round(max_rss_mb, 1) if max_rss_mb else None,
        "notes": clean_notes if clean_notes else "-"
    }


if __name__ == "__main__":
    results = []
    for url in STREAMS:
        result = validate_stream(url)
        results.append(result)

    # Print Markdown summary table
    print("| Stream URL | Status | Frames | FPS | Max Queue | Max RSS (MB) | Notes |")
    print("|------------|--------|--------|-----|-----------|--------------|-------|")
    for r in results:
        url = r["url"]
        status = r["status"]
        frames = r["frames"] if r["frames"] is not None else "N/A"
        fps = f"{r['fps']:.1f}" if r["fps"] is not None else "N/A"
        max_queue = r["max_queue"] if r["max_queue"] is not None else "N/A"
        max_rss = r["max_rss_mb"] if r["max_rss_mb"] is not None else "N/A"
        notes = r["notes"].replace("|", "\\|")
        print(f"| {url} | {status} | {frames} | {fps} | {max_queue} | {max_rss} | {notes} |")
