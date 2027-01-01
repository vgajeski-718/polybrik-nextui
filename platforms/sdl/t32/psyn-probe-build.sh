#!/bin/sh
# Builds psyn_probe: the 1.1 synth library from source as a static 32-bit Linux program.
#   T32_PREFIX=arm-linux-gnueabihf- platforms/sdl/t32/psyn-probe-build.sh OUT
set -eu
ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"; T="$ROOT/tracker-ce"; mkdir -p "$1"; OUT="$(cd "$1" && pwd)"
P="${T32_PREFIX:-arm-linux-gnueabihf-}"
INC="-I$T/synth/include -I$T/synth/config -I$T/synth/source -I$T/synth -I$T/synth-plugin-sdk/include -I$T/util/3rdparty/nanopb -I$T/util/3rdparty -I$T/util/include"
# As cmake/t32-armhf.cmake, plus the library's own floating point flags (synth/makefile).
ARCH="-march=armv8-a -mthumb -mfloat-abi=hard -mfpu=fp-armv8 -mfp16-format=ieee -fshort-enums"
OPT="-O2 -fsingle-precision-constant -ffast-math -ffunction-sections -fdata-sections -w"
DEF="-D_FILE_OFFSET_BITS=64 -DPRODUCT_TRACKER_PLUS -DPLATFORM_SDL -DNDEBUG"
CXX="${P}g++ -std=gnu++20 -fno-exceptions -fno-rtti -include cstdint -include cassert -Wno-psabi $ARCH $OPT $DEF $INC"
CC="${P}gcc -std=gnu11 $ARCH $OPT $DEF $INC"
cd "$T"
{ for f in $(find synth/source synth/config -name '*.cpp') util/source/AudioCS.cpp util/3rdparty/fmt/format.cc "$ROOT/platforms/sdl/t32/psyn_probe.cpp"; do
      echo "$CXX -c $f -o $OUT/$(echo "$f" | tr '/ ' '__').o"; done
  for f in $(find synth/source util/3rdparty/nanopb -name '*.c'); do echo "$CC -c $f -o $OUT/$(echo "$f" | tr '/' '_').o"; done
} | xargs -P"$(nproc)" -I{} sh -c '{} || { echo "FAILED: {}" | tail -c 200; exit 255; }'
# fast-math start-up code is left out on purpose: no -ffast-math here
$CXX -fno-fast-math $ARCH -static "$OUT"/*.o -Wl,--gc-sections -o "$OUT/psyn_probe"
file "$OUT/psyn_probe"
