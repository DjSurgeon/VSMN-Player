#!/usr/bin/env python3
"""
Fault-Injection Chaos Soak Test for IPTV Player.
Starts a local HTTP server with chaotic endpoints and runs the player binary against them.
"""
import argparse
import http.server
import os
import random
import resource
import subprocess
import threading
import time
from http import HTTPStatus
from typing import Dict, List, Tuple

# Global server port (set after server starts)
SERVER_PORT = 0

class ChaosHandler(http.server.BaseHTTPRequestHandler):
    """HTTP request handler for chaos endpoints."""
    def do_GET(self):
        if self.path == '/http403.m3u8':
            self.send_error(HTTPStatus.FORBIDDEN)
        elif self.path == '/http500.m3u8':
            self.send_error(HTTPStatus.INTERNAL_SERVER_ERROR)
        elif self.path == '/corrupt.m3u8':
            self.send_response(HTTPStatus.OK)
            self.send_header('Content-Type', 'text/html')
            self.end_headers()
            self.wfile.write(b'<html><body>not a playlist</body></html>')
        elif self.path == '/corrupt_ts.m3u8':
            self.send_response(HTTPStatus.OK)
            self.send_header('Content-Type', 'application/vnd.apple.mpegurl')
            self.end_headers()
            # Live playlist pointing to /garbage.ts
            playlist = (
                '#EXTM3U\n'
                '#EXT-X-VERSION:3\n'
                '#EXT-X-TARGETDURATION:2\n'
                '#EXT-X-MEDIA-SEQUENCE:0\n'
                '#EXTINF:2.0,\n'
                '/garbage.ts\n'
            )
            self.wfile.write(playlist.encode())
        elif self.path == '/garbage.ts':
            self.send_response(HTTPStatus.OK)
            self.send_header('Content-Type', 'video/mp2t')
            self.end_headers()
            # 64KB random bytes
            self.wfile.write(os.urandom(64 * 1024))
        elif self.path == '/slow.m3u8':
            self.send_response(HTTPStatus.OK)
            self.send_header('Content-Type', 'application/vnd.apple.mpegurl')
            self.end_headers()
            playlist = (
                '#EXTM3U\n'
                '#EXT-X-VERSION:3\n'
                '#EXT-X-TARGETDURATION:2\n'
                '#EXT-X-MEDIA-SEQUENCE:0\n'
                '#EXTINF:2.0,\n'
                '/slow_drop.ts\n'
            )
            self.wfile.write(playlist.encode())
        elif self.path == '/slow_drop.ts':
            self.send_response(HTTPStatus.OK)
            self.send_header('Content-Type', 'video/mp2t')
            self.end_headers()
            # Send 200 bytes/sec for 1.5 seconds then close
            start = time.monotonic()
            chunk = b'x' * 200
            while time.monotonic() - start < 1.5:
                try:
                    self.wfile.write(chunk)
                    self.wfile.flush()
                except (BrokenPipeError, ConnectionResetError):
                    break
                time.sleep(1.0)
            # Abrupt close: just return without writing more
        else:
            self.send_error(HTTPStatus.NOT_FOUND)

    def log_message(self, format, *args):
        # Suppress default log messages
        pass

def start_server(port: int) -> http.server.ThreadingHTTPServer:
    server = http.server.ThreadingHTTPServer(('127.0.0.1', port), ChaosHandler)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    return server

def find_player_binary() -> str:
    """Return path to player binary."""
    candidates = [
        '/workspace/build/src/iptv_player',
        './run_player.sh'
    ]
    for cand in candidates:
        if os.path.exists(cand):
            return cand
    raise FileNotFoundError('Player binary not found')

def run_scenario(player_bin: str, url: str, duration: int) -> Tuple[int, bool, bool, float]:
    """
    Run player with given URL and duration.
    Returns (returncode, timed_out, rss_failed, peak_rss_mb)
    """
    cmd = [player_bin, '--headless', '--duration', str(duration), url]
    timeout = duration + 6
    try:
        proc = subprocess.run(cmd, timeout=timeout, capture_output=True)
        returncode = proc.returncode
        timed_out = False
    except subprocess.TimeoutExpired as e:
        returncode = -1
        timed_out = True
    # Get peak RSS of children (in KB on Linux, bytes on macOS? resource.getrusage returns KB on Linux)
    usage = resource.getrusage(resource.RUSAGE_CHILDREN)
    peak_rss_kb = usage.ru_maxrss
    # On Linux, ru_maxrss is in kilobytes; on macOS, it's in bytes. Assume Linux.
    peak_rss_mb = peak_rss_kb / 1024.0
    rss_failed = peak_rss_mb >= 400.0
    return returncode, timed_out, rss_failed, peak_rss_mb

def main():
    parser = argparse.ArgumentParser(description='Chaos Soak Test for IPTV Player')
    parser.add_argument('--minutes', type=float, default=1.0, help='Total soak duration in minutes')
    parser.add_argument('--per-run', type=int, default=3, help='Duration per run in seconds (passed to player)')
    args = parser.parse_args()

    global SERVER_PORT
    # Start server on random port
    server = start_server(0)
    SERVER_PORT = server.server_address[1]
    print(f'Chaos server started on port {SERVER_PORT}')

    player_bin = find_player_binary()
    print(f'Using player binary: {player_bin}')

    # Define scenarios
    base_url = f'http://127.0.0.1:{SERVER_PORT}'
    scenarios = {
        'dead_port': 'http://127.0.0.1:1/dead.m3u8',
        'http_403': f'{base_url}/http403.m3u8',
        'http_500': f'{base_url}/http500.m3u8',
        'corrupt_m3u8': f'{base_url}/corrupt.m3u8',
        'corrupt_ts': f'{base_url}/corrupt_ts.m3u8',
        'slow_drop': f'{base_url}/slow.m3u8',
        'crlf_long_url': f'{base_url}/corrupt_ts.m3u8?pad=' + 'a'*2100 + '|User-Agent=Bad\r\nX-Evil:1|Referer=http://x\r\n'
    }

    # Statistics per scenario
    stats = {name: {'runs': 0, 'passes': 0, 'crashes': 0, 'hangs': 0, 'rss_fails': 0, 'max_rss_mb': 0.0} for name in scenarios}

    end_time = time.monotonic() + args.minutes * 60
    scenario_names = list(scenarios.keys())
    idx = 0

    try:
        while time.monotonic() < end_time:
            name = scenario_names[idx % len(scenario_names)]
            url = scenarios[name]
            idx += 1

            returncode, timed_out, rss_failed, peak_rss_mb = run_scenario(player_bin, url, args.per_run)

            stats[name]['runs'] += 1
            stats[name]['max_rss_mb'] = max(stats[name]['max_rss_mb'], peak_rss_mb)

            if timed_out:
                stats[name]['hangs'] += 1
                outcome = 'HANG'
            elif returncode < 0:
                stats[name]['crashes'] += 1
                outcome = 'CRASH'
            elif rss_failed:
                stats[name]['rss_fails'] += 1
                outcome = 'RSS_FAIL'
            else:
                stats[name]['passes'] += 1
                outcome = 'PASS'

            print(f'[{time.monotonic():.1f}] {name:15} {outcome:8} rss={peak_rss_mb:.1f}MB', flush=True)
    finally:
        server.shutdown()
        server.server_close()

    # Generate report
    total_runs = sum(s['runs'] for s in stats.values())
    total_crashes = sum(s['crashes'] for s in stats.values())
    total_hangs = sum(s['hangs'] for s in stats.values())
    total_rss_fails = sum(s['rss_fails'] for s in stats.values())
    peak_rss_overall = max(s['max_rss_mb'] for s in stats.values())

    report_lines = []
    report_lines.append('# Chaos Soak Test Report\n')
    report_lines.append(f'**Total Runs:** {total_runs}')
    report_lines.append(f'**Crashes:** {total_crashes}')
    report_lines.append(f'**Hangs:** {total_hangs}')
    report_lines.append(f'**RSS Fails:** {total_rss_fails}')
    report_lines.append(f'**Peak RSS MB:** {peak_rss_overall:.1f}\n')
    report_lines.append('## Per-Scenario Breakdown\n')
    report_lines.append('| Scenario | Runs | Passes | Crashes | Hangs | RSS Fails | Max RSS (MB) |')
    report_lines.append('|----------|------|--------|---------|-------|-----------|--------------|')
    for name, s in stats.items():
        report_lines.append(f'| {name} | {s["runs"]} | {s["passes"]} | {s["crashes"]} | {s["hangs"]} | {s["rss_fails"]} | {s["max_rss_mb"]:.1f} |')

    report_path = '/workspace/reports/chaos_soak_report.md'
    with open(report_path, 'w') as f:
        f.write('\n'.join(report_lines))

    print(f'\nReport written to {report_path}')

    # Exit code
    if total_crashes == 0 and total_hangs == 0 and total_rss_fails == 0:
        print('SOAK TEST PASSED')
        return 0
    else:
        print('SOAK TEST FAILED')
        return 1

if __name__ == '__main__':
    exit(main())
