# Source after setting root. Defaults remain compatible with existing Brick builds.
PHONEME_TARGET="${PHONEME_TARGET:-brick}"
helper_rpath='$ORIGIN/../lib'
software_3d=false
case "$PHONEME_TARGET" in
 brick)
  target_toolchain=/mnt/d/baiduyun/home/arm10.3
  target_include=/mnt/d/baiduyun/home/arm11.2/aarch64-none-linux-gnu/include
  target_lib=/mnt/d/baiduyun/home/lib-trimui
  target_sdl="$root/build/sdl"
  target_m3g="$root/build/m3g"
  frontend_flags=()
  graphics_flags=()
  graphics_es1=(-lEGL -lGLES_CM)
  graphics_es2=(-lEGL -lGLESv2)
  ;;
 flip)
  target_toolchain=/mnt/d/baiduyun/home/arm11.2
  target_include="$target_toolchain/aarch64-none-linux-gnu/include"
  target_lib=/mnt/d/baiduyun/home/lib-flip
  target_sdl="$root/build/sdl-flip"
  target_m3g="$root/build/m3g-flip"
  frontend_flags=()
  graphics_flags=(-DPHONEME_EGL_GBM)
  graphics_es1=(-lmali)
  graphics_es2=(-lmali)
  ;;
 mini)
  target_toolchain=/opt/mmiyoo
  target_sdl="$root/build/sdl-mini"
  target_m3g="$root/build/m3g-mini"
  frontend_flags=(-DPHONEME_MINI_INPUT)
  graphics_flags=()
  # Link the SDK ABI. On the device the same names resolve to firmware libraries.
  graphics_es1=(-lEGL -lGLESv1_CM)
  graphics_es2=(-lEGL -lGLESv2)
  if [ "${PHONEME_MINI_SOFT3D:-0}" = 1 ]; then
   software_3d=true
   target_sdl="$root/build/sdl-mini-software"
   target_m3g="$root/build/m3g-mini-software"
   graphics_es1=()
   graphics_es2=()
  fi
  ;;
 *) echo "Unsupported PHONEME_TARGET: $PHONEME_TARGET" >&2;exit 1;;
esac
toolchain="${PHONEME_TOOLCHAIN:-$target_toolchain}"
sysroot="${PHONEME_SYSROOT:-}"
if [ "$PHONEME_TARGET" = mini ]; then
 sysroot="${sysroot:-${MINI_SYSROOT:-$toolchain/arm-buildroot-linux-gnueabihf/sysroot}}"
 cc="${PHONEME_CC:-${MINI_CC:-$toolchain/bin/arm-linux-gnueabihf-gcc}}"
 cxx="${PHONEME_CXX:-${MINI_CXX:-$toolchain/bin/arm-linux-gnueabihf-g++}}"
 libdir="${PHONEME_LIB_DIR:-$sysroot/usr/lib}"
else
 cc="${PHONEME_CC:-${AARCH64_CC:-$toolchain/bin/aarch64-none-linux-gnu-gcc}}"
 cxx="${PHONEME_CXX:-${AARCH64_CXX:-$toolchain/bin/aarch64-none-linux-gnu-g++}}"
 libdir="${PHONEME_LIB_DIR:-${TRIMUI_LIB:-$target_lib}}"
 if [ -n "${PHONEME_TOOLCHAIN:-}" ]; then
  target_include="$toolchain/aarch64-none-linux-gnu/include"
 fi
fi
compiler_flags=()
if [ -n "$sysroot" ]; then
 compiler_flags+=("--sysroot=$sysroot")
 target_include="$sysroot/usr/include"
fi
sdl_include="${SDL2_INCLUDE:-$target_include/SDL2}"
graphics_include="${PHONEME_GRAPHICS_INCLUDE:-$sdl_include/..}"
sdl_build="${PHONEME_SDL_BUILD_DIR:-$target_sdl}"
m3g_build="${PHONEME_M3G_BUILD_DIR:-$target_m3g}"
export PHONEME_TARGET PHONEME_LIB_DIR="$libdir"
export PHONEME_SDL_BUILD_DIR="$sdl_build" PHONEME_M3G_BUILD_DIR="$m3g_build"

# Some firmware SDKs supply versioned ELF files without the SONAME symlink.
# Use the same file for linking and packaging.
target_library() {
 local soname="$1" file
 local matches=()
 if [ -f "$libdir/$soname" ]; then
  printf '%s\n' "$soname"
  return
 fi
 for file in "$libdir/$soname".*; do
  if [ -f "$file" ]; then matches+=("${file##*/}"); fi
 done
 if [ "${#matches[@]}" -eq 1 ]; then
  printf '%s\n' "${matches[0]}"
  return
 fi
 printf 'Provide %s (or one versioned file) in %s.\n' "$soname" "$libdir" >&2
 return 1
}
