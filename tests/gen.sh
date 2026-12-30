#!/usr/bin/env bash
# Usage: tests/gen.sh path/to/chgen [compiler...]   (default: cc)
set -uo pipefail
bin=$(realpath "$1"); shift
[ $# -gt 0 ] || set -- cc
root=$(realpath "$(dirname "$0")/..")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
fail=0
check() { # name, command...
    local name=$1; shift
    if "$@" > "$tmp/log" 2>&1; then echo "ok    $name"; else echo "FAIL  $name"; cat "$tmp/log"; fail=1; fi
}
exits() { # status, text, command...
    local want=$1 text=$2; shift 2
    local out status
    out=$("$@" 2>&1); status=$?
    echo "exit $status: $out"
    [ $status = "$want" ] && [[ $out == *"$text"* ]]
}
compiles() { # compiler: every .c, and every header on its own, in every configuration
    local def
    for def in -DNONE -DCOND_A -DCOND_B "-DCOND_A -DCOND_B" -D_WIN32; do compiles_with "$1" $def || return 1; done
}
compiles_with() {
    local f cc="$*"
    for f in $(find . -name "*.c"); do
        $cc -std=c23 -Wall -Wextra -Werror -Igen -c "$f" -o "$tmp/o" || return 1
    done
    for f in $(cd gen && find . -name '*.h'); do
        printf '#include "%s"\n' "${f#./}" > "$tmp/h.c"
        $cc -std=c23 -Wall -Wextra -Werror -Wno-unused-function -Igen -fsyntax-only "$tmp/h.c" || return 1
    done
}

# Generated headers match the expected ones, and compile.
for dir in examples/0* tests/gen/*; do
    name=$(basename "$dir")
    mkdir -p "$tmp/$name"
    for f in "$root/$dir"/*; do
        case $(basename "$f") in gen | app.c | cmake-build-*) ;; *) cp -r "$f" "$tmp/$name/" ;; esac
    done
    cd "$tmp/$name" || exit 2
    check "$name generates" "$bin"
    check "$name matches" diff -r "$root/$dir/gen" gen
    for cc in "$@"; do check "$name compiles with $cc" compiles "$cc"; done
done

cd "$tmp/01-basic" || exit 2
# The macro header rejects compilers that are too old. Their version is faked here.
macros() { # text or "", compiler and flags...
    local want=$1 out; shift
    out=$("$@" -w -fsyntax-only -x c gen/chgen_macros.h 2>&1)
    echo "$out"
    if [ -n "$want" ]; then [[ $out == *"$want"* ]]; else [ -z "$out" ]; fi
}
for cc in "$@"; do
    if "$cc" -dM -E -x c /dev/null | grep -q __clang__; then
        old=(-U__clang_major__ -D__clang_major__=20) message="chgen needs Clang 21 or newer"
        check "$cc: Apple's Clang isn't checked" macros "" "$cc" -std=c23 "${old[@]}" -D__apple_build_version__=1
    else
        old=(-U__GNUC__ -D__GNUC__=13) message="chgen needs GCC 14 or newer"
    fi
    check "$cc: this version is accepted" macros "" "$cc" -std=c23
    check "$cc: an old version is an error" macros "$message" "$cc" -std=c23 "${old[@]}"
    check "$cc: C17 is an error" macros "chgen needs C23" "$cc" -std=c17
done
touch -d '2001-01-01' gen/*/vec.h gen/chgen_macros.h
check "unchanged files are left alone" exits 0 "" "$bin"
check "unchanged files keep their time" test -z "$(find gen -name '*.h' -newermt 2002-01-01)"

echo 'PKG int added(void) { return 1; }' >> src/main/vec.c
check "a change rewrites only its header" exits 0 "wrote gen/package/vec.h" "$bin"
check "other headers keep their time" test "$(find gen -name '*.h' -newermt 2002-01-01)" = gen/package/vec.h

cp -r gen before
printf '#include "private/aaa.h"\n#include "chgen_macros.h"\nPUB int good(void);\n' > src/main/aaa.c
printf '#include "private/bad.h"\n#include "chgen_macros.h"\nPUB DEFINE_LIST(int);\n' > src/main/bad.c
check "an error is reported" exits 1 "src/main/bad.c:3:1: error: can't parse this declaration" "$bin"
check "an error writes nothing" diff -r before gen
rm src/main/bad.c

mkdir -p gen/public; echo 'int mine;' > gen/public/aaa.h; rm -r before; cp -r gen before
check "a handwritten header is an error" exits 1 "gen/public/aaa.h: error: chgen didn't write this" "$bin"
check "a handwritten header is kept" diff -r before gen
rm gen/public/aaa.h

# Each folder in tests/errors has the messages it should give.
for dir in "$root"/tests/errors/*/; do
    name=$(basename "$dir")
    cd "$dir" || exit 2
    check "$name errors" diff -u expected.txt <("$bin" 2>&1; echo "exit $?")
    check "$name writes nothing" test ! -e gen
done

mkdir -p "$tmp/empty"; cd "$tmp/empty" || exit 2
check "a missing source folder is an error" exits 2 "can't open src/main" "$bin"
exit $fail
