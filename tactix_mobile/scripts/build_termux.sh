#!/usr/bin/env bash
set -euo pipefail

# Native on-phone build script for Termux (Android).
# Prerequisites in Termux:
#   pkg update && pkg install -y clang make

if ! command -v clang++ >/dev/null 2>&1; then
  echo "ERROR: clang++ not found. Run: pkg update && pkg install -y clang make"
  exit 1
fi

echo "=== Building Tactix Artist 3.0 natively for Android (Termux) ==="
make -f Makefile.mobile \
  CXX=clang++ \
  EXTRA_CXXFLAGS="-fPIE -DNDEBUG" \
  EXTRA_LDFLAGS="-pie -static-libstdc++" \
  TARGET="tactix-artist-android"

echo ""
echo "=== Quick UCI smoke test ==="
printf "uci\nquit\n" | ./tactix-artist-android | head -n 5
echo ""
echo "=== DONE: ./tactix-artist-android ==="
echo "To copy into DroidFish's folder (if storage access is set up via termux-setup-storage):"
echo "  cp tactix-artist-android ~/storage/shared/DroidFish/uci/"
