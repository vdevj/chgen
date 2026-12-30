#!/usr/bin/env bash
# Usage: tests/scan.sh path/to/chgen [--update]
set -uo pipefail
bin=$(realpath "$1")
update=${2:-}
cd "$(dirname "$0")/.."
fail=0

for src in tests/scan/*.c examples/*/src/main/*.c; do
    case $src in
        tests/*) want=${src%.c}.txt ;;
        *) want=tests/scan/$(cut -d/ -f2 <<< "$src")-$(basename "$src" .c).txt ;;
    esac
    got=$("$bin" scan "$src" 2>&1; echo "exit $?")
    if [ "$update" = --update ]; then
        echo "$got" > "$want"
    elif diff -u "$want" <(echo "$got"); then
        echo "ok    $src"
    else
        echo "FAIL  $src"
        fail=1
    fi
done
exit $fail
