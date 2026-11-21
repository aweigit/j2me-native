#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
"$root/scripts/build-pcsl.sh"
"$root/scripts/build-cldc.sh"
"$root/scripts/build-midp.sh"
"$root/scripts/build-sdl.sh"
