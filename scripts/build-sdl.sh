#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
source "$root/scripts/target-env.sh"
sdl_lib=$(target_library libSDL2-2.0.so.0)
ttf_lib=$(target_library libSDL2_ttf-2.0.so.0)
image_lib=$(target_library libSDL2_image-2.0.so.0)
z_lib=$(target_library libz.so.1)
mkdir -p "$sdl_build"
"$root/scripts/build-amr.sh"
"$cc" "${compiler_flags[@]}" -O2 "${frontend_flags[@]}" -Wall -Wextra -std=gnu11 -I"$sdl_include" -I"$sdl_include/.." -I"$root/port" \
 "$root/port/phoneme_sdl.c" "$root/port/pm_settings.c" "$root/port/pm_audio.c" "$root/port/pm_amr.c" "$root/third_party/audio/stb_vorbis.c" "$root/port/jar_manifest.c" -o "$sdl_build/phoneme-sdl" \
 "$sdl_build/amr/amrnb/.libs/libopencore-amrnb.a" \
 -L"$libdir" -Wl,-rpath-link,"$libdir" -Wl,-rpath,'$ORIGIN/../lib' "-l:$sdl_lib" "-l:$z_lib" -lm

"$cc" "${compiler_flags[@]}" -O2 "${frontend_flags[@]}" -Wall -Wextra -std=gnu11 -I"$sdl_include" -I"$sdl_include/.." -I"$root/port" \
 "$root/port/launcher.c" "$root/port/pm_settings.c" "$root/port/pm_library.c" "$root/port/jar_manifest.c" -o "$sdl_build/phoneme-launcher" \
 -L"$libdir" -Wl,-rpath-link,"$libdir" -Wl,-rpath,'$ORIGIN/../lib' "-l:$ttf_lib" "-l:$image_lib" "-l:$sdl_lib" "-l:$z_lib"

"$root/scripts/build-m3g.sh"

"$root/scripts/build-micro3d.sh"
