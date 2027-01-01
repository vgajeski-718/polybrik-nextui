#!/bin/sh
# Builds and stages PolyBrik.pak on Linux with Debian 11's own GCC 10 armhf cross compiler, in place of the
# crosstool-NG toolchain (toolchain/README.md). Run as root in a debian:bullseye container, from the repo root:
#   docker run --rm --platform linux/amd64 -v "$PWD":/src -w /src debian:bullseye sh platforms/sdl/t32/build-debian.sh
# Output: build-t32app/pak/PolyBrik.pak. Same GCC generation as the synth archives (std::span layout);
# Debian's glibc 2.31 supports kernels from 3.2.
set -eu
export DEBIAN_FRONTEND=noninteractive
# Debian 11 has left the main mirrors. snapshot.debian.org keeps every dated state of the archive, and the image
# names the one it was made from in commented lines; fall back to a fixed date.
L=/etc/apt/sources.list
if grep -q '^# *deb http://snapshot' "$L"; then
    sed -n 's/^# *\(deb http:\/\/snapshot\)/\1/p' "$L" > "$L.new" && mv "$L.new" "$L"
else
    S=http://snapshot.debian.org/archive; D=20260815T000000Z
    printf 'deb %s/debian/%s bullseye main\ndeb %s/debian-security/%s bullseye-security main\n' $S $D $S $D > "$L"
fi
cat "$L"
printf 'Acquire::Check-Valid-Until "false";\nAcquire::Retries "8";\n' > /etc/apt/apt.conf.d/99snapshot
apt-get update -qq
apt-get install -y -qq --no-install-recommends ca-certificates curl bzip2 xz-utils binutils file git make perl \
    python3-pip gcc libc6-dev gcc-arm-linux-gnueabihf g++-arm-linux-gnueabihf libc6-dev-armhf-cross >/dev/null
pip3 install -q "cmake>=3.24,<4"   # CMakeLists.txt uses LINK_GROUP; Debian 11 has 3.18
export T32_PREFIX=arm-linux-gnueabihf- T32_GLIBC=sysroot
git config --global --add safe.directory "$PWD"
sh platforms/sdl/t32/deps.sh build-t32app
cmake -S platforms/sdl -B build-t32app/app -DCMAKE_TOOLCHAIN_FILE="$PWD/platforms/sdl/cmake/t32-armhf.cmake" \
    -DT32_DEPS="$PWD/build-t32app/deps"
cmake --build build-t32app/app -j"$(nproc)"
sh platforms/sdl/pak/deploy-t32.sh --stage-only build-t32app/app
