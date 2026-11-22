#!/bin/sh
appdir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd) || exit 1
cd "$appdir" || exit 1
if [ -f "$appdir/device.sh" ]; then . "$appdir/device.sh"; fi
export MIDP_HOME="$appdir"
export MIDP_CONFIG_DIR="$appdir/lib"
if [ -f "$appdir/MiSans-Normal.ttf" ]; then export PHONEME_FONT="$appdir/MiSans-Normal.ttf"; fi
export LD_LIBRARY_PATH="$appdir/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
logdir=$(mktemp -d /tmp/phoneme-test-XXXXXX) || exit 1
trap 'rm -rf "$logdir"' EXIT HUP INT TERM
run_check() {
    marker=$1
    shift
    printf 'SELF_TEST_BEGIN %s\n' "$marker"
    "$@" > "$logdir/output" 2>&1
    result=$?
    cat "$logdir/output"
    if [ "$result" -eq 0 ] && grep -Fq "$marker" "$logdir/output"; then
        printf 'SELF_TEST_PASS %s\n' "$marker"
        return 0
    fi
    printf 'SELF_TEST_FAIL %s command_exit=%s\n' "$marker" "$result"
    return 1
}

run_3d_checks() {
    graphics_status=0
    run_check M3G_SMOKE_OK "$appdir/bin/phoneme-sdl" "$appdir/tests/brick-m3g-test.jar" M3GSmoke || {
        [ "${PHONEME_DEVICE:-}" = mini ] || return 1
        graphics_status=1
    }
    run_check MICRO3D_SMOKE_OK "$appdir/bin/phoneme-sdl" "$appdir/tests/brick-micro3d-test.jar" Micro3DSmoke || return 1
    return "$graphics_status"
}

self_test_status=0
if [ "${PHONEME_DEVICE:-}" = mini ]; then
    # Collect the firmware 3D results even when another test is unavailable.
    run_3d_checks || self_test_status=1
fi

run_check BRICK_CLDC_SMOKE_OK "$appdir/bin/cldc_vm" -cp "$appdir/tests/brick-smoke.jar" BrickSmoke || exit 1
run_check JIT_FOLDED_EXPRESSION_OK "$appdir/bin/cldc_vm" -cp "$appdir/tests/brick-smoke.jar" JitFoldedExpressionSmoke || exit 1
run_check SDL_SELF_TEST_OK "$appdir/bin/phoneme-sdl" --self-test || exit 1
export PHONEME_TEST_BUTTONS=1
run_check SDL_KEYMAP_SELF_TEST_OK "$appdir/bin/phoneme-sdl" --self-test || exit 1
unset PHONEME_TEST_BUTTONS
run_check NOKIA_GRAPHICS_OK "$appdir/bin/phoneme-sdl" "$appdir/tests/brick-nokia-test.jar" || exit 1
run_check MIDP_CJK_OK "$appdir/bin/phoneme-sdl" "$appdir/tests/brick-font-test.jar" || exit 1
run_check MIDP_PROPERTIES_OK "$appdir/bin/phoneme-sdl" "$appdir/tests/brick-properties-test.jar" || exit 1
sms_jar="$appdir/tests/brick-sms-test.jar"
if [ ! -f "$sms_jar" ] || [ ! -r "$sms_jar" ] || [ ! -s "$sms_jar" ]; then
    printf 'SELF_TEST_FAIL MIDP_SMS_SMOKE_OK unavailable_jar=%s\n' "$sms_jar"
    exit 1
fi
run_check MIDP_SMS_SMOKE_OK "$appdir/bin/phoneme-sdl" "$sms_jar" SmsSmoke || exit 1
run_check FILE_CONNECTION_SMOKE_OK "$appdir/bin/phoneme-sdl" "$appdir/tests/brick-file-connection-test.jar" FileConnectionSmoke || exit 1
export PHONEME_TEST_INPUT=1
run_check BRICK_MIDP_SMOKE_OK "$appdir/bin/phoneme-sdl" "$appdir/tests/brick-midp-test.jar" || exit 1
for marker in MIDP_RMS_OK MIDP_METADATA_OK MIDP_PAINT_OK MIDP_KEY_OK SDL_TONE; do
    grep -q "$marker" "$logdir/output" || exit 1
done
run_check MIDP_AUDIO_OK "$appdir/bin/phoneme-sdl" "$appdir/tests/brick-audio-test.jar" AudioSmoke || exit 1
if [ "${PHONEME_DEVICE:-}" != mini ]; then
    run_3d_checks || exit 1
fi
[ "$self_test_status" -eq 0 ] || exit "$self_test_status"
echo PHONEME_SELF_TEST_OK
