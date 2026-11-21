#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
source "$root/scripts/vm-env.sh"
if [ ! -f "$root/build/freetype-install/lib/libfreetype.a" ]; then "$root/scripts/build-freetype.sh"; fi
python3 "$root/port/m3g/generate.py"
python3 "$root/port/micro3d/generate-gl.py"
export TOOLS_DIR="$root/phoneME/tools"
export JDK_DIR="$root/tools/jdk7"
export CLDC_DIST_DIR="$cldc_dist"
export PCSL_OUTPUT_DIR="$root/build/pcsl"
export GNU_TOOLS_DIR="$root/tools/arm32"
export LD_LIBRARY_PATH="$root/tools/sysroot/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export PATH="$root/tools/host32/bin:$PATH"
midp_flags=(
 SUBSYSTEM_CONFIGURATION_FILES_LIST=files_sdl.lst \
 CPU=arm TARGET_DEVICE=trimui MIDP_OUTPUT_DIR="$midp_build" \
 GCC_LIBS="$root/build/freetype-install/lib/libfreetype.a -lpthread -lm" USE_AMS_EXECUTABLE=true
)
if [ "$#" -eq 0 ] && [ ! -x "$midp_build/bin/arm/runMidlet" ]; then
    make -C "$root/phoneME/midp/build/linux_trimui" "${midp_flags[@]}" run_skinromizer
fi
make -C "$root/phoneME/midp/build/linux_trimui" "${midp_flags[@]}" "$@"
