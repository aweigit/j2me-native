#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$root/dist"
archive=phoneME-trimui-source
case "${PHONEME_TARGET:-brick}" in flip) archive=phoneME-flip-source;; mini) archive=phoneME-mini-source;; esac
cached_sources=()
for source in downloads/freetype-2.14.3.tar.xz downloads/timgm6mb-soundfont_1.3-5_all.deb; do
    if [ -f "$root/$source" ]; then cached_sources+=("$source"); fi
done
tar --exclude='phoneME/.git' --exclude='phoneME/tools/output' \
 --exclude='tests/*-raw' --exclude='tests/raw' --exclude='tests/classes' --exclude='tests/rawclasses' \
 -czf "$root/dist/$archive.tar.gz" -C "$root" \
 phoneME port scripts tests tools/host32 tools/arm32 README.md README-TRIMUI.md README-FLIP.md README-MINI.md docs/j2me.png docs/screenshots third_party/audio third_party/m3g-upstream third_party/micro3d-upstream third_party/jpeg \
 downloads/freetype-2.14.3.tar.xz.sha256 downloads/audio-sources.sha256 downloads/amr-sources.sha256 downloads/micro3d-sources.sha256 "${cached_sources[@]}"
(cd "$root/dist" && sha256sum "$archive.tar.gz" > "$archive.tar.gz.sha256")
printf 'Source archive: %s\n' "$root/dist/$archive.tar.gz"
