#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
source "$root/scripts/target-env.sh"
mkdir -p "$sdl_build"
"$cc" "${compiler_flags[@]}" -O2 "${graphics_flags[@]}" -I"$graphics_include" -I"$root/port" -c "$root/port/pm_egl.c" -o "$sdl_build/micro3d-egl.o"
python3 "$root/port/micro3d/generate-gl.py"
software_sources=()
optimization=(-O2)
if "$software_3d"; then
 optimization=(-O3 -fno-math-errno -DPHONEME_SOFT3D)
 software_sources=("$root/port/soft3d/api.cpp" "$root/port/soft3d/raster.cpp" "$root/port/soft3d/micro3d.cpp")
fi
"$cxx" "${compiler_flags[@]}" "${optimization[@]}" "${graphics_flags[@]}" -I"$root/port" -Wall -Wextra -std=gnu++11 -I"$root/port/micro3d/include" -I"$root/port/m3g/include" -I"$graphics_include" "$root/port/micro3d/server.cpp" "$sdl_build/micro3d-egl.o" "${software_sources[@]}" \
 -L"$libdir" -Wl,-rpath-link,"$libdir" -Wl,-rpath,"$helper_rpath" -static-libstdc++ -static-libgcc "${graphics_es2[@]}" -lm -o "$sdl_build/phoneme-micro3d"
