#!/usr/bin/env bash
# Build SKYSENTRY rpi-core on Linux (Mint/Pi).
set -euo pipefail

BUILD_DIR="${BUILD_DIR:-build}"

if ! pkg-config --exists libmosquitto 2>/dev/null; then
  echo "ERROR: libmosquitto dev not found."
  echo "  sudo apt install libmosquitto-dev mosquitto libsqlite3-dev cmake g++ ninja-build"
  exit 1
fi

cmake -S . -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR" -j"$(nproc)"

echo
echo "Binaries:"
echo "  $BUILD_DIR/sky-core   (run with: ./$BUILD_DIR/sky-core /etc/skysentry/skysentry.json)"
echo "  $BUILD_DIR/sky-tests  (self-test; run it)"
