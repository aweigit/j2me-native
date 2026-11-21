#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
export LD_LIBRARY_PATH="$root/tools/sysroot/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
make -C "$root/phoneME/pcsl" -j4 PCSL_PLATFORM=linux_arm_gcc \
 GNU_TOOLS_DIR="$root/tools/arm32" PCSL_OUTPUT_DIR="$root/build/pcsl" \
 NETWORK_MODULE=bsd/generic "$@"
