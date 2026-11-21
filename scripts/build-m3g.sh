#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
source "$root/scripts/target-env.sh"
z_lib=$(target_library libz.so.1)
mkdir -p "$sdl_build" "$m3g_build"
export PHONEME_M3G_VENDOR="$m3g_build/vendor"
python3 "$root/port/m3g/prepare.py"
python3 "$root/port/m3g/generate.py"
vendor="$m3g_build/vendor"
flags=("${compiler_flags[@]}" -O2 -fno-strict-aliasing -ffp-contract=off "${graphics_flags[@]}" -I"$root/port" -DM3G_TARGET_ANDROID -DM3G_GL_ES_1_1 -I"$root/port/m3g/include" -I"$vendor/inc" -I"$vendor" -I"$graphics_include")
software_sources=()
if "$software_3d"; then
 flags+=(-O3 -fno-math-errno -DPHONEME_SOFT3D)
 software_sources=("$root/port/soft3d/api.cpp" "$root/port/soft3d/raster.cpp")
elif [ "$PHONEME_TARGET" = mini ]; then
 flags+=(-DPHONEME_M3G_SWIFTSHADER)
fi
"$cc" "${flags[@]}" -std=gnu99 -c "$vendor/src/m3g_core.c" -o "$m3g_build/core.o"
"$cc" "${flags[@]}" -std=gnu99 -c "$root/port/pm_egl.c" -o "$m3g_build/egl.o"
"$cxx" "${flags[@]}" -std=gnu++11 -I"$root/port/m3g" "$root/port/m3g/server.cpp" "$vendor/CSynchronization.cpp" "$vendor/src/m3g_android.cpp" "$vendor/src/m3g_android_gl.cpp" "$m3g_build/core.o" "$m3g_build/egl.o" \
 "${software_sources[@]}" -L"$libdir" -Wl,-rpath-link,"$libdir" -Wl,-rpath,"$helper_rpath" -static-libstdc++ -static-libgcc "${graphics_es1[@]}" "-l:$z_lib" -lm -lpthread -o "$sdl_build/phoneme-m3g"
