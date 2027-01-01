#!/bin/sh
# Builds and stages PolyBrik.pak on Linux with Debian 11's own GCC 10 armhf cross compiler, in place of the
# crosstool-NG toolchain (toolchain/README.md). Run as root in a debian:bullseye container, from the repo root:
#   docker run --rm --platform linux/amd64 -v "$PWD":/src -w /src debian:bullseye sh platforms/sdl/t32/build-debian.sh
# Output: build-t32app/pak/PolyBrik.pak. Same GCC generation as the synth archives (std::span layout);
# Debian's glibc 2.31 supports kernels from 3.2.
set -eu
. platforms/sdl/t32/debian-setup.sh
git config --global --add safe.directory "$PWD"
sh platforms/sdl/t32/deps.sh build-t32app
cmake -S platforms/sdl -B build-t32app/app -DCMAKE_TOOLCHAIN_FILE="$PWD/platforms/sdl/cmake/t32-armhf.cmake" \
    -DT32_DEPS="$PWD/build-t32app/deps"
cmake --build build-t32app/app -j"$(nproc)"
sh platforms/sdl/pak/deploy-t32.sh --stage-only build-t32app/app
