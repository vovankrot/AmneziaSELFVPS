#!/bin/sh
set -eu
CONFIG_DIR=/opt/amnezia/naiveproxy
if [ ! -s "$CONFIG_DIR/Caddyfile" ]; then exec tail -f /dev/null; fi
export GODEBUG=multipathtcp=0
exec caddy run --config "$CONFIG_DIR/Caddyfile" --adapter caddyfile
