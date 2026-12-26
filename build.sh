#!/bin/sh
# build.sh - convenience build for three common targets.
#
#   ./build.sh desktop      native build on this machine (demo/CI)
#   ./build.sh device       native build ON the ARM device (Armbian/pmOS)
#   ./build.sh cross        cross build from an x86_64 host to aarch64
#
# Cross build needs the toolchain file cmake/toolchain-aarch64.cmake
# and the CMAKE_SYSROOT / QT_HOST_PATH environment variables.
set -eu

TARGET=${1:-desktop}
BUILD_DIR=build-$TARGET

case "$TARGET" in
  desktop)
    cmake -B "$BUILD_DIR" -S . \
          -DCMAKE_BUILD_TYPE=Release \
          -DCASPIAN_WITH_KIRIGAMI=OFF -DCASPIAN_BUILD_TESTS=ON
    cmake --build "$BUILD_DIR" -j"$(nproc)"
    ;;
  device)
    # On the device there is no Kirigami-less fallback needed: use Kirigami.
    cmake -B "$BUILD_DIR" -S . \
          -DCMAKE_BUILD_TYPE=Release -DCASPIAN_WITH_KIRIGAMI=ON
    cmake --build "$BUILD_DIR" -j"$(nproc)"
    ;;
  cross)
    cmake -B "$BUILD_DIR" -S . \
          -DCMAKE_BUILD_TYPE=Release -DCASPIAN_WITH_KIRIGAMI=ON \
          -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-aarch64.cmake \
          -DCMAKE_SYSROOT="$CMAKE_SYSROOT" \
          -DQT_HOST_PATH="$QT_HOST_PATH"
    cmake --build "$BUILD_DIR" -j"$(nproc)"
    ;;
  *) echo "usage: build.sh [desktop|device|cross]" >&2; exit 2 ;;
esac

echo "Build finished: $BUILD_DIR/"
