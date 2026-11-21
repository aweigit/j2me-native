#!/bin/sh
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd) || exit 1
appdir=$(CDPATH= cd -- "$here/../phoneME" && pwd) || exit 1
cd "$appdir" || exit 1
{
    echo "phoneME Miyoo Mini self-test"
    uname -a
    ./self-test.sh
    result=$?
    echo "SELF_TEST_EXIT_STATUS=$result"
    exit "$result"
} > self-test.log 2>&1
