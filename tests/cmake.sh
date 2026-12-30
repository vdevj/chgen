#!/usr/bin/env bash
# Tests chgen_headers() with Ninja and Makefiles, and with chgen installed or from source.
# Usage: tests/cmake.sh [path/to/cmake [path/to/ninja]]
set -uo pipefail
cmake=${1:-cmake}
ninja=${2:-ninja}
root=$(realpath "$(dirname "$0")/..")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

project() { # generator, how to get chgen
    mkdir -p src/main
    { echo 'cmake_minimum_required(VERSION 3.21)'; echo 'project(demo C)'; echo 'set(CMAKE_C_STANDARD 23)'; echo "$2"
      echo 'add_executable(demo src/main/main.c src/main/a.c)'; echo 'chgen_headers(demo)'; } > CMakeLists.txt
    printf '#include "private/a.h"\n#include "chgen_macros.h"\nPKG struct s { int x; };\nPKG int f(struct s s) { return s.x; }\n' > src/main/a.c
    printf '#include "package/a.h"\nint main(void) { return f((struct s){.x = 3}) + (int)sizeof(struct s); }\n' > src/main/main.c
    local args=(-G "$1" -DCMAKE_BUILD_TYPE=Debug "-DCMAKE_PREFIX_PATH=$tmp/installed")
    [ "$1" = Ninja ] && args+=("-DCMAKE_MAKE_PROGRAM=$ninja")
    "$cmake" -S . -B out "${args[@]}"
}
build() { "$cmake" --build out -j 4; }
returns() { out/demo; [ $? = "$1" ]; }

suite() { # name, generator, how to get chgen
    local name=$1 fail=0
    mkdir -p "$tmp/$name"; cd "$tmp/$name" || return 2
    check() { local what=$1; shift
        if "$@" > log 2>&1; then echo "ok    $name: $what"; else echo "FAIL  $name: $what"; tail -20 log; fail=1; fi; }
    check "configures" project "$2" "$3"
    check "builds without any headers" build
    check "runs" returns 7
    sed -i 's/int x; }/int x; int y; }/' src/main/a.c
    check "builds after a struct changed" build
    check "rebuilt the file that uses the struct" returns 11
    touch -d '2001-01-01' gen/package/a.h
    check "builds with nothing to do" build
    check "didn't touch the headers" test gen/package/a.h -ot CMakeLists.txt
    echo 'int forgotten;' >> src/main/a.c
    check "an error stops the build" eval '! build'
    check "the error is shown" eval '[[ $(build 2>&1) == *"a.c:5:1: error: forgotten has no marker"* ]]'
    sed -i '$d' src/main/a.c
    printf '#include "private/b.h"\n#include "chgen_macros.h"\nPKG int g(void) { return 40; }\n' > src/main/b.c
    sed -i 's#a.c)#a.c src/main/b.c)#' CMakeLists.txt
    sed -i 's#f((#g() + f((#; s#^int main#\#include "package/b.h"\nint main#' src/main/main.c
    check "builds with a new file" build
    sed -i 's/C_STANDARD 23/C_STANDARD 17/' CMakeLists.txt
    check "C17 is an error" eval '[[ $(build 2>&1) == *"chgen needs C23"* ]]'
    sed -i 's/C_STANDARD 17/C_STANDARD 23/' CMakeLists.txt
    check "builds as C23 again" build
    check "used the new file" returns 51
    printf 'package_dir = "internal"\nmacros_header = "demoMacros.h"\n' > chgen.toml
    sed -i 's#"package/#"internal/#; s#chgen_macros.h#demoMacros.h#' src/main/*.c
    check "builds with a renamed folder" build
    sed -i 's/int y; }/int y, z; }/' src/main/a.c
    check "builds after another change" build
    check "tracks headers in the renamed folder" returns 55
    { echo 'allow_public = false'; cat chgen.toml; } > new; mv new chgen.toml; rm -r gen
    check "builds without public headers" build
    check "makes no public folder" test ! -e gen/public
    return $fail
}

make -C "$root" -s install PREFIX="$tmp/installed" > "$tmp/install.log" 2>&1 || { cat "$tmp/install.log"; exit 1; }
source="add_subdirectory($root chgen EXCLUDE_FROM_ALL)"
suite ninja-installed Ninja 'find_package(chgen REQUIRED)' > "$tmp/1" & a=$!
suite make-installed "Unix Makefiles" 'find_package(chgen REQUIRED)' > "$tmp/2" & b=$!
suite ninja-source Ninja "$source" > "$tmp/3" & c=$!
# As when an app and a library that it uses each have a copy.
suite ninja-two-copies Ninja "$source
add_subdirectory($root chgen2 EXCLUDE_FROM_ALL)" > "$tmp/4" & d=$!
status=0
for p in $a $b $c $d; do wait $p || status=1; done
cat "$tmp"/[1234]
exit $status
