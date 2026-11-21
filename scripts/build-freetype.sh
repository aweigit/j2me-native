#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
archive="$root/downloads/freetype-2.14.3.tar.xz"
expected=36bc4f1cc413335368ee656c42afca65c5a3987e8768cc28cf11ba775e785a5f
if [ ! -f "$archive" ]; then
 mkdir -p "$root/downloads"
 curl --fail --location --retry 2 --connect-timeout 20 --max-time 300 -o "$archive" \
  https://download.savannah.gnu.org/releases/freetype/freetype-2.14.3.tar.xz
fi
if [ "$(sha256sum "$archive" | cut -d ' ' -f1)" != "$expected" ]; then
 echo 'FreeType archive checksum mismatch' >&2; exit 1
fi
source_dir="$root/third_party/freetype-2.14.3"
if [ ! -f "$source_dir/configure" ]; then
 mkdir -p "$root/third_party"
 tar -xf "$root/downloads/freetype-2.14.3.tar.xz" -C "$root/third_party"
fi
export LD_LIBRARY_PATH="$root/tools/sysroot/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
mkdir -p "$root/build/freetype-arm"
cd "$root/build/freetype-arm"
if [ ! -f config.status ]; then
 CFLAGS="-O2" LDFLAGS="-static" CC="$root/tools/arm32/bin/gcc" AR="$root/tools/arm32/bin/ar" RANLIB="$root/tools/arm32/bin/ranlib" \
 "$source_dir/configure" --host=arm-linux-gnueabihf --prefix="$root/build/freetype-install" \
 --disable-shared --enable-static --without-zlib --without-bzip2 --without-png --without-harfbuzz --without-brotli
fi
make -j4
make install
