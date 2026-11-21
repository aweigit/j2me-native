#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"

fail() {
    echo "$*" >&2
    exit 1
}

case "${1:-}" in
    brick) script=build-trimui.sh ;;
    flip) script=build-flip.sh ;;
    mini) script=build-mini.sh ;;
    *) fail "Use build-trimui.sh, build-flip.sh, or build-mini.sh." ;;
esac
export PHONEME_TARGET="$1"
shift

usage() {
    cat <<EOF
Usage: scripts/$script [options]

  --vm MODE               c (default), asm (JIT off), or jit (PHONEME_VM)
  --toolchain DIR         SDK directory containing bin/ (PHONEME_TOOLCHAIN)
  --cc PATH               Cross GCC for the frontend and 3D helpers (PHONEME_CC)
  --cxx PATH              Cross G++ for the 3D helpers (PHONEME_CXX)
  --lib-dir DIR           Device link and runtime libraries (PHONEME_LIB_DIR)
  --sysroot DIR           Compiler sysroot (PHONEME_SYSROOT)
  --sdl-include DIR       Directory containing SDL.h (SDL2_INCLUDE)
  --graphics-include DIR  Directory containing EGL/ and GLES/ (PHONEME_GRAPHICS_INCLUDE)
  --software-3d           Build Mini's native CPU 3D backend
  --reuse-vm              Reuse the selected mode's existing VM outputs
  --no-package            Skip building test JARs and creating release archives
  -h, --help              Show this help

Without options, build the ARM32 C interpreter and device binaries, then create
runtime and source archives under dist/. See the device README for SDK defaults.
EOF
}

reuse_vm=false
package=true
while [ "$#" -gt 0 ]; do
    case "$1" in
        -h|--help) usage; exit 0 ;;
        --reuse-vm) reuse_vm=true; shift; continue ;;
        --no-package) package=false; shift; continue ;;
        --software-3d)
            [[ "$PHONEME_TARGET" == mini ]] || fail "--software-3d is only available for Mini."
            export PHONEME_MINI_SOFT3D=1
            shift
            continue
            ;;
        --vm) variable=PHONEME_VM ;;
        --toolchain) variable=PHONEME_TOOLCHAIN ;;
        --cc) variable=PHONEME_CC ;;
        --cxx) variable=PHONEME_CXX ;;
        --lib-dir) variable=PHONEME_LIB_DIR ;;
        --sysroot) variable=PHONEME_SYSROOT ;;
        --sdl-include) variable=SDL2_INCLUDE ;;
        --graphics-include) variable=PHONEME_GRAPHICS_INCLUDE ;;
        *) fail "Unknown option: $1. See scripts/$script --help." ;;
    esac
    [[ -n "${2:-}" && "$2" != --* ]] || fail "Missing value for $1."
    export "$variable=$2"
    shift 2
done

source "$root/scripts/vm-env.sh"
source "$root/scripts/target-env.sh"
command -v "$cc" >/dev/null || fail "Cross GCC not found: $cc. Set --toolchain or --cc."
command -v "$cxx" >/dev/null || fail "Cross G++ not found: $cxx. Set --toolchain or --cxx."
[[ -z "$sysroot" || -d "$sysroot" ]] || fail "Sysroot not found: $sysroot. Set --sysroot."
[[ -d "$libdir" ]] || fail "Device libraries not found: $libdir. Set --lib-dir."
for header in SDL.h SDL_ttf.h SDL_image.h; do
    [[ -f "$sdl_include/$header" ]] || fail "$header not found in $sdl_include. Set --sdl-include."
done
[[ -f "$graphics_include/EGL/egl.h" && -f "$graphics_include/GLES/gl.h" &&
   -f "$graphics_include/GLES2/gl2.h" ]] ||
    fail "EGL/GLES headers not found in $graphics_include. Set --graphics-include."

if ! "$reuse_vm" || "$package"; then
    [[ -x "$root/tools/jdk7/bin/javac" ]] || fail "JDK 7 is missing. Run scripts/bootstrap-tools.sh."
fi
if ! "$reuse_vm"; then
    [[ -x "$root/tools/sysroot/usr/bin/arm-linux-gnueabihf-gcc-9" ]] ||
        fail "The shared ARM32 compiler is missing. Run scripts/bootstrap-tools.sh."
    command -v gcc-9 >/dev/null && command -v g++-9 >/dev/null ||
        fail "Install host GCC/G++ 9 to build the shared VM."
fi

# The three builds share VM outputs and generated 3D sources.
mkdir -p "$root/build"
exec 9>"$root/build/.target-build.lock"
flock 9

printf 'Target: %s\nVM mode: %s\nGCC: %s\nG++: %s\nLibraries: %s\nSDL headers: %s\nGraphics headers: %s\n' \
    "$PHONEME_TARGET" "$PHONEME_VM" "$cc" "$cxx" "$libdir" "$sdl_include" "$graphics_include"
if [[ -n "$sysroot" ]]; then printf 'Sysroot: %s\n' "$sysroot"; fi
if "$reuse_vm"; then
    [[ -x "$midp_build/bin/arm/runMidlet" && -x "$cldc_dist/bin/cldc_vm" ]] ||
        fail "VM outputs for '$PHONEME_VM' are missing. Build this mode without --reuse-vm first."
    if "$package"; then
        [[ -x "$cldc_dist/bin/preverify" && -f "$cldc_dist/lib/cldc_classes.zip" &&
           -f "$midp_build/classes.zip" && -d "$midp_build/lib" && -d "$midp_build/appdb" ]] ||
            fail "Packaging inputs for '$PHONEME_VM' are missing. Build this mode without --reuse-vm first."
    fi
else
    "$root/scripts/build-pcsl.sh"
    "$root/scripts/build-cldc.sh"
    "$root/scripts/build-midp.sh"
fi
"$root/scripts/build-sdl.sh"
printf 'CLDC: %s\nMIDP: %s\n' "$cldc_dist" "$midp_build"
printf 'Device binaries: %s\n' "$sdl_build"
if "$package"; then
    "$root/scripts/build-tests.sh"
    "$root/scripts/package.sh"
    "$root/scripts/package-source.sh"
fi
