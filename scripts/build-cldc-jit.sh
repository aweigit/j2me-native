#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
export PHONEME_VM=jit
export PHONEME_CLDC_BUILD_DIR="${PHONEME_JIT_BUILD_DIR:-$root/build/cldc-jit}"
exec "$root/scripts/build-cldc.sh" "$@"
