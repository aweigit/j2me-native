#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
source "$root/scripts/vm-env.sh"
cd "$root"
jdk="$root/tools/jdk7"
cldc_classes="$cldc_dist/lib/cldc_classes.zip"
midp_classes="$cldc_classes:$midp_build/classes.zip"

build_test() {
    local name="$1" source="$2" manifest="$3"
    shift 3
    local classes="$test_build/test-classes/$name"
    local classpath="$midp_classes"
    local sources=("$source")
    local jar_flags=(cf "$test_build/$name.jar")
    if [ -n "$manifest" ]; then
        jar_flags=(cfm "$test_build/$name.jar" "tests/midp/$manifest")
    else
        classpath="$cldc_classes"
        sources+=("tests/cldc/JitFoldedExpressionSmoke.java" "tests/cldc/JitDivisionSmoke.java")
    fi
    mkdir -p "$classes/raw" "$classes/verified"
    "$jdk/bin/javac" -encoding UTF-8 -source 1.4 -target 1.4 \
        -bootclasspath "$classpath" -d "$classes/raw" "${sources[@]}"
    "$cldc_dist/bin/preverify" -classpath "$classpath" -d "$classes/verified" "$classes/raw"
    "$jdk/bin/jar" "${jar_flags[@]}" -C "$classes/verified" . "$@"
}

build_test brick-smoke tests/cldc/BrickSmoke.java ""
build_test brick-midp-test tests/midp/BrickMidlet.java MANIFEST.MF
build_test brick-nokia-test tests/midp/NokiaSmoke.java NOKIA.MF
build_test brick-font-test tests/midp/FontSmoke.java FONT.MF
build_test brick-properties-test tests/midp/PropertiesSmoke.java PROPERTIES.MF
build_test brick-sms-test tests/midp/SmsSmoke.java SMS.MF
build_test brick-audio-test tests/midp/AudioSmoke.java AUDIO.MF -C tests/audio .
build_test brick-m3g-test tests/midp/M3GSmoke.java M3G.MF -C tests/m3g controller.m3g
build_test brick-micro3d-test tests/midp/Micro3DSmoke.java MICRO3D.MF \
    -C tests/micro3d triangle.mbac -C tests/micro3d move.mtra -C tests/micro3d red.bmp \
    -C tests/micro3d transparent.bmp -C tests/micro3d triangle-alpha.mbac
build_test brick-exit-save-test tests/midp/ExitSaveSmoke.java EXIT-SAVE.MF -C tests/audio tone.mid
build_test brick-m3g-perf tests/midp/M3GPerf.java M3G-PERF.MF
build_test brick-graphics-2d-perf tests/midp/Graphics2DBench.java GRAPHICS-2D-PERF.MF
build_test brick-file-connection-test tests/midp/FileConnectionSmoke.java FILE-CONNECTION.MF
