#!/usr/bin/env bash
# Compiles the hand-written expected headers in every example.
# Usage: examples/check.sh [compiler...]   (default: gcc clang)
set -euo pipefail
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
[ $# -gt 0 ] || set -- gcc clang
warn=(-Wall -Wextra -Werror -pedantic -Wno-unused-function)

for cc in "$@"; do
    for dir in [0-9]*/; do
        dir=${dir%/}
        for def in -DCHGEN_CHECK -D_WIN32; do
            objs=()
            for c in "$dir"/src/main/*.c; do
                o="$tmp/$(basename "$c" .c).o"
                "$cc" -std=c23 "${warn[@]}" "$def" -I"$dir/gen" -c "$c" -o "$o"
                objs+=("$o")
            done
            # Every header must compile when it is the only include.
            for h in "$dir"/gen/{public,package,private}/*.h; do
                [ -e "$h" ] || continue
                printf '#include "%s"\nint chgen_check;\n' "${h#"$dir/gen/"}" > "$tmp/h.c"
                "$cc" -std=c23 "${warn[@]}" "$def" -I"$dir/gen" -fsyntax-only "$tmp/h.c"
            done
            # Library users can use older C.
            if [ -e "$dir/app.c" ]; then
                "$cc" -std=c11 "${warn[@]}" "$def" -I"$dir/gen" "$dir/app.c" "${objs[@]}" -o "$tmp/app"
                "$tmp/app" > /dev/null
            fi
        done
        echo "ok  $cc  $dir"
    done
done
