#!/bin/sh
mini=false
# Resolve a supplied JAR before changing to the application directory.
case "${1-}" in
    *.jar|*.JAR|*.jad|*.JAD)
        case "$1" in /*) ;; *) jar="$PWD/$1"; shift; set -- "$jar" "$@";; esac
        ;;
esac
appdir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd) || exit 1
cd "$appdir" || exit 1
if "$mini"; then exec > "$appdir/launcher.log" 2>&1; fi
if [ -z "${PHONEME_FONT:-}" ]; then
    if [ -f "$appdir/MiSans-Normal.ttf" ]; then PHONEME_FONT="$appdir/MiSans-Normal.ttf";
    else PHONEME_FONT="$appdir/lib/ui.ttf"; fi
fi
export PHONEME_FONT
export PHONEME_UI_FONT="${PHONEME_UI_FONT:-$PHONEME_FONT}"
export MIDP_HOME="$appdir"
export MIDP_CONFIG_DIR="$appdir/lib"
case "${1-}" in
    --self-test|--manager)
        if [ "$1" = --manager ]; then shift; fi
        exec "$appdir/bin/phoneme-sdl" "$@" ;;
    *)
        if "$mini"; then
            "$appdir/bin/phoneme-launcher" "$@"
            result=$?
            echo "LAUNCHER_PROCESS_EXIT_STATUS=$result"
            exit "$result"
        fi
        exec "$appdir/bin/phoneme-launcher" "$@" ;;
esac
