#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
source "$root/scripts/vm-env.sh"
export JDK_DIR="$root/tools/jdk7"
export JVMWorkSpace="$root/phoneME/cldc"
export JVMBuildSpace="$cldc_build"
export GNU_TOOLS_DIR="$root/tools/arm32"
export PATH="$root/tools/host32/bin:$PATH"
export LD_LIBRARY_PATH="$root/tools/sysroot/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
mkdir -p "$JVMBuildSpace"
vm_flags=()
if [ "$PHONEME_VM" != c ]; then
    export PHONEME_ARM_JIT=1
    vm_flags=(ENABLE_COMPILER=true ENABLE_SOFT_FLOAT=false ENABLE_ARM_VFP=true
              ALWAYS_LSW_FIRST_FOR_DOUBLE=true)
    if [ "$PHONEME_VM" = asm ]; then
        vm_flags+=(PHONEME_ARM_INTERPRETER=1)
    fi
fi
make -C "$JVMWorkSpace/build/$cldc_target" product \
 PCSL_DIST_DIR="$root/build/pcsl/linux_arm" ENABLE_PCSL=true \
 ENABLE_CLDC_11=true ENABLE_ISOLATES=false ENABLE_COMPILATION_WARNINGS=true \
 ENABLE_JAVA_DEBUGGER=false ENABLE_ROM_DEBUGGER=false \
 PARALLEL_ARGS=-j4 "${vm_flags[@]}" "$@"
