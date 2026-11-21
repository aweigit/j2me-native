#!/bin/bash
# Local extraction only. Tested with Ubuntu 20.04 amd64 package repositories.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
command -v gcc-9 >/dev/null
command -v g++-9 >/dev/null
mkdir -p "$root/downloads/debs" "$root/tools/sysroot" "$root/tools/jdk7"
cd "$root/downloads/debs"
apt-get download fonts-wqy-microhei gcc-9-arm-linux-gnueabihf g++-9-arm-linux-gnueabihf \
 cpp-9-arm-linux-gnueabihf binutils-arm-linux-gnueabihf \
 libgcc-9-dev-armhf-cross libstdc++-9-dev-armhf-cross \
 libc6-dev-armhf-cross linux-libc-dev-armhf-cross libc6-armhf-cross \
 libgcc-s1-armhf-cross libstdc++6-armhf-cross libasan5-armhf-cross \
 libatomic1-armhf-cross libgomp1-armhf-cross libubsan1-armhf-cross \
 libc6-i386 libc6-dev-i386 lib32gcc-9-dev lib32stdc++-9-dev lib32stdc++6 lib32gcc-s1
for package in ./*.deb; do dpkg-deb -x "$package" "$root/tools/sysroot"; done
cd "$root"
archive="$root/downloads/zulu7-complete.tar.gz"
expected=8a7387c1ed151474301b6553c6046f865dc6c1e1890bcf106acc2780c55727c8
if [ ! -f "$archive" ] || [ "$(sha256sum "$archive" | cut -d ' ' -f1)" != "$expected" ]; then
 curl --fail --location --retry 2 --connect-timeout 20 --max-time 900 \
  -o "$archive" https://cdn.azul.com/zulu/bin/zulu7.56.0.11-ca-jdk7.0.352-linux_x64.tar.gz
fi
if [ "$(sha256sum "$archive" | cut -d ' ' -f1)" != "$expected" ]; then
 echo 'JDK archive checksum mismatch' >&2; exit 1
fi
tar -xzf "$archive" -C tools/jdk7 --strip-components=1
