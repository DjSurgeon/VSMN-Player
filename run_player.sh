#!/bin/bash
set -e

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Ensure runtime shared libraries from container are present in build/lib
if [ ! -f "$DIR/build/lib/libglfw.so.3" ]; then
    mkdir -p "$DIR/build/lib"
    docker cp iptv-player-dev:/usr/lib/x86_64-linux-gnu/libglfw.so.3.3 "$DIR/build/lib/" 2>/dev/null || true
    docker cp iptv-player-dev:/usr/lib/x86_64-linux-gnu/libglfw.so.3 "$DIR/build/lib/" 2>/dev/null || true
    docker cp iptv-player-dev:/usr/lib/x86_64-linux-gnu/libGLEW.so.2.2.0 "$DIR/build/lib/" 2>/dev/null || true
    docker cp iptv-player-dev:/usr/lib/x86_64-linux-gnu/libGLEW.so.2.2 "$DIR/build/lib/" 2>/dev/null || true
fi

export LD_LIBRARY_PATH="$DIR/build/lib:${LD_LIBRARY_PATH}"

if [ ! -f "$DIR/build/src/iptv_player" ]; then
    echo "Error: $DIR/build/src/iptv_player not found. Please compile first."
    exit 1
fi

exec "$DIR/build/src/iptv_player" "$@"
