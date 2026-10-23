#!/bin/bash
set -e

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export LD_LIBRARY_PATH="$DIR/build/lib:${LD_LIBRARY_PATH}"

if [ ! -f "$DIR/build/src/iptv_player" ]; then
    echo "Error: $DIR/build/src/iptv_player not found. Please compile first."
    exit 1
fi

exec "$DIR/build/src/iptv_player" "$@"
