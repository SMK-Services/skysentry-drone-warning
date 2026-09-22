#!/usr/bin/env bash
# Run sky-core with defaults for a local (Linux Mint) dev box.
# Override via env: SKY_BROKER, SKY_CONFIG, SKY_USER, SKY_PASS
set -uo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
BIN="$HERE/build/sky-core"
if [ ! -x "$BIN" ]; then
  echo "sky-core not built yet - run ./build.sh first"
  exit 1
fi

CONFIG="${SKY_CONFIG:-$HERE/skysentry.json}"
[ -f "$CONFIG" ] || CONFIG="$HERE/skysentry.json.example"

exec "$BIN" "$CONFIG"
