#!/usr/bin/env bash
set -euo pipefail

# Build Tactix Artist 3.0 Android binaries (arm64-v8a & armeabi-v7a) for DroidFish.
# Works in Google Colab, GitHub Codespaces, or any x86_64 Linux terminal.

NDK_VERSION="r26d"
NDK_DIR="${ANDROID_NDK_HOME:-$PWD/android-ndk-${NDK_VERSION}}"
API_LEVEL="${API_LEVEL:-21}"
OUT_DIR="$PWD/android_out"

mkdir -p "$OUT_DIR"

if [ ! -d "$NDK_DIR" ]; then
  echo "=== Downloading Android NDK ${NDK_VERSION} ==="
  curl -sSL -o /tmp/ndk.zip "https://dl.google.com/android/repository/android-ndk-${NDK_VERSION}-linux.zip"
  unzip -q /tmp/ndk.zip -d "$PWD"
  rm -f /tmp/ndk.zip
fi

TOOLCHAIN="$NDK_DIR/toolchains/llvm/prebuilt/linux-x86_64/bin"
if [ ! -d "$TOOLCHAIN" ]; then
  echo "ERROR: Could not find NDK LLVM toolchain at $TOOLCHAIN"
  exit 1
fi

echo "=== Building arm64-v8a (most modern Android phones) ==="
make -f Makefile.mobile clean
make -f Makefile.mobile \
  CXX="$TOOLCHAIN/aarch64-linux-android${API_LEVEL}-clang++" \
  EXTRA_CXXFLAGS="-march=armv8-a -fPIE -DNDEBUG" \
  EXTRA_LDFLAGS="-pie -static-libstdc++" \
  TARGET="$OUT_DIR/tactix-artist-arm64"

echo "=== Building armeabi-v7a (older 32-bit Android phones) ==="
make -f Makefile.mobile \
  CXX="$TOOLCHAIN/armv7a-linux-androideabi${API_LEVEL}-clang++" \
  EXTRA_CXXFLAGS="-march=armv7-a -mfloat-abi=softfp -mfpu=neon -fPIE -DNDEBUG" \
  EXTRA_LDFLAGS="-pie -static-libstdc++" \
  TARGET="$OUT_DIR/tactix-artist-armv7"

echo ""
echo "=== DONE ==="
ls -lh "$OUT_DIR/"
file "$OUT_DIR/"* 2>/dev/null || true
echo ""
echo "Copy android_out/tactix-artist-arm64 to your phone's DroidFish/uci/ folder!"
