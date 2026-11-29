#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
source "$root/scripts/vm-env.sh"
source "$root/scripts/target-env.sh"
package_name="phoneME-$PHONEME_TARGET"
if "$software_3d"; then package_name="$package_name-software"; fi
package_name="$package_name$vm_suffix"
pkg="$root/dist/$package_name"
# Recreate generated Mini libraries so obsolete graphics libraries cannot
# override the handheld's native SDL2 dependencies after an incremental build.
if [ "$PHONEME_TARGET" = mini ]; then rm -rf "$pkg/lib"; fi
mkdir -p "$pkg/bin" "$pkg/lib" "$pkg/tests" "$pkg/legal" "$pkg/games" "$pkg/userdata" "$pkg/data"
cp "$midp_build/bin/arm/runMidlet" "$sdl_build/phoneme-sdl" "$sdl_build/phoneme-launcher" "$sdl_build/phoneme-m3g" "$sdl_build/phoneme-micro3d" "$pkg/bin/"
cp -a "$midp_build/lib/." "$pkg/lib/"
cp -a "$midp_build/appdb" "$pkg/"
cp "$cldc_dist/bin/cldc_vm" "$pkg/bin/"
if [ "$PHONEME_TARGET" != mini ]; then
 for soname in libSDL2-2.0.so.0 libSDL2_ttf-2.0.so.0 libSDL2_image-2.0.so.0 libz.so.1; do
  library=$(target_library "$soname")
  cp "$libdir/$library" "$pkg/lib/$soname"
 done
fi
case "$PHONEME_TARGET" in
 flip|mini) cp "$root/port/$PHONEME_TARGET-device.sh" "$pkg/device.sh";;
esac
cp "$root/third_party/audio/TimGM6mb.sf2" "$pkg/lib/"
cp "$root/third_party/audio/TimGM6mb-copyright.txt" "$pkg/legal/TimGM6mb-copyright.txt"
cp "$root/third_party/audio/TinySoundFont-LICENSE" "$root/third_party/audio/minimp3-LICENSE" "$pkg/legal/"
cp "$root/third_party/audio/opencore-amr-0.1.6/LICENSE" "$pkg/legal/OpenCORE-AMR-Apache-2.0.txt"
cp "$root/third_party/audio/OPENCORE-AMR-UPSTREAM.txt" "$pkg/legal/"
cp "$root/third_party/m3g-upstream/EPL-1.0.html" "$root/third_party/m3g-upstream/UPSTREAM.txt" "$pkg/legal/"
cp "$root/third_party/micro3d-upstream/LICENSE" "$pkg/legal/Micro3D-Apache-2.0.txt"
cp "$root/third_party/micro3d-upstream/UPSTREAM.txt" "$pkg/legal/Micro3D-UPSTREAM.txt"
cp "$root/third_party/audio/stb_vorbis.c" "$pkg/legal/stb_vorbis-source-and-license.c"
cp "$root/third_party/jpeg/LICENSE.txt" "$pkg/legal/stb_image-LICENSE.txt"
cp "$root/port/assets/ui.ttf" "$pkg/lib/ui.ttf"
cp "$root/port/assets/FONT-LICENSE.txt" "$pkg/legal/"
cp "$test_build"/{brick-midp-test,brick-smoke,brick-nokia-test,brick-font-test,brick-properties-test,brick-audio-test,brick-m3g-test,brick-micro3d-test,brick-exit-save-test,brick-m3g-perf,brick-graphics-2d-perf,brick-sms-test,brick-file-connection-test}.jar "$pkg/tests/"
if [ "$PHONEME_TARGET" = brick ]; then
 cp "$root/README-TRIMUI.md" "$pkg/README.md"
else
 cp "$root/README-TRIMUI.md" "$pkg/README-COMMON.md"
 sed 's/README-TRIMUI\.md/README-COMMON.md/g' "$root/README-${PHONEME_TARGET^^}.md" > "$pkg/README.md"
fi
cp "$root/phoneME/legal/"*.txt "$pkg/legal/"
cp "$root/third_party/freetype-2.14.3/docs/FTL.TXT" "$pkg/legal/FreeType-FTL.txt"
cp "$root/port/launch.sh" "$root/port/config.json" "$root/port/self-test.sh" "$root/port/icon.png" "$root/port/launcher.example.ini" "$pkg/"
if [ "$PHONEME_TARGET" != brick ]; then
 python3 - "$pkg/config.json" "$PHONEME_TARGET" <<'PYCONFIG'
import json,sys
p=sys.argv[1]
s=json.load(open(p));s['package']='org.phoneme.miyoo'+sys.argv[2]
with open(p,'w') as f: json.dump(s,f,ensure_ascii=False,indent=2);f.write('\n')
PYCONFIG
fi
if [ "$PHONEME_TARGET" = mini ]; then
 readelf=$("$cc" "${compiler_flags[@]}" -print-prog-name=readelf)
 strip=$("$cc" "${compiler_flags[@]}" -print-prog-name=strip)
 python3 "$root/scripts/package-mini-libs.py" "$sysroot" "$pkg" "$libdir" "$readelf" "$strip"
fi
chmod +x "$pkg/launch.sh" "$pkg/self-test.sh" "$pkg/bin/"*
tar --exclude="$package_name/inbox" --exclude="$package_name/trash" --exclude="$package_name/data/*" \
 -czf "$root/dist/$package_name.tar.gz" -C "$root/dist" "$package_name"
(cd "$root/dist" && sha256sum "$package_name.tar.gz" > "$package_name.tar.gz.sha256")
printf 'Runtime archive: %s\n' "$pkg.tar.gz"

if [ "$PHONEME_TARGET" = mini ]; then
 python3 "$root/scripts/package-mini-zip.py" "$pkg" "$root/dist/$package_name.zip"
 (cd "$root/dist" && sha256sum "$package_name.zip" > "$package_name.zip.sha256")
fi
