#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
source "$root/scripts/target-env.sh"
amr_source="$root/third_party/audio/opencore-amr-0.1.6"
amr_build="$sdl_build/amr"
mkdir -p "$amr_build"
cd "$amr_build"
CC="$cc" CXX="$cxx" \
AR="$("$cc" -print-prog-name=ar)" RANLIB="$("$cc" -print-prog-name=ranlib)" \
CFLAGS="${compiler_flags[*]} -O2 -fno-strict-aliasing -fwrapv" \
CXXFLAGS="${compiler_flags[*]} -O2 -fno-strict-aliasing -fwrapv" \
 "$amr_source/configure" --host="$("$cc" -dumpmachine)" \
 --disable-shared --enable-static --disable-amrnb-encoder --disable-examples
# Upstream compiles its portable decoder as C. Build only AMR-NB, without
# encoders, AMR-WB, C++ runtime dependencies, or a device-side shared library.
make -C amrnb -j"${JOBS:-4}"
