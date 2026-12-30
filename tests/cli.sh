#!/usr/bin/env bash
# Tests chgen's commands and config file. Usage: tests/cli.sh path/to/chgen
set -uo pipefail
bin=$(realpath "$1")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
fail=0
# Runs chgen in the current folder: name, exit status, text in its output, arguments...
run() {
    local name=$1 want=$2 text=$3 out status; shift 3
    out=$("$bin" "$@" 2>&1); status=$?
    if [ $status = "$want" ] && [[ $out == *"$text"* ]]; then echo "ok    $name"
    else echo "FAIL  $name (exit $status)"; echo "$out"; fail=1; fi
}
is() { # name, command...
    local name=$1; shift
    if "$@"; then echo "ok    $name"; else echo "FAIL  $name"; fail=1; fi
}
files() { find . -mindepth 1 | sort | tr '\n' ' '; }
new() { cd "$(mktemp -d -p "$tmp")" || exit 2; }

run "version" 0 "chgen " --version
new
run "init" 0 "created chgen.toml" init
is "init creates files" test "$(files)" = "./chgen.toml ./gen ./gen/chgen_macros.h ./src ./src/main "
cp chgen.toml ../default.toml
run "init again" 2 "chgen.toml already exists" init
run "a new project is up to date" 0 "" --check
printf '#include "private/a.h"\n#include "chgen_macros.h"\nPUB int a;\n' > src/main/a.c
run "check finds a missing header" 1 "gen/public/a.h: error: missing: run chgen" --check
is "check writes nothing" test ! -e gen/public
run "generate" 0 "wrote gen/public/a.h"
run "check passes" 0 "" --check
sed -i 's/int a/long a/' src/main/a.c
run "check finds a stale header" 1 "gen/public/a.h: error: out of date: run chgen" --check
is "check doesn't update it" grep -q 'int a' gen/public/a.h
run "update" 0 "wrote gen/public/a.h"

mkdir -p src/main/net; mv src/main/a.c src/main/net/b.c
sed -i 's#private/a.h#private/net/b.h#' src/main/net/b.c
run "check finds a left over header" 1 "gen/public/a.h: error: left over: run chgen" --check
is "check doesn't remove it" test -e gen/public/a.h
echo 'int mine;' > gen/public/mine.h
run "left over headers are removed" 0 "removed gen/public/a.h"
is "handwritten headers are kept" test -e gen/public/mine.h
is "only the left over header is gone" test ! -e gen/public/a.h -a -e gen/public/net/b.h
rm src/main/net/b.c
run "the last header in a folder" 0 "removed gen/public/net/b.h"
is "empty folders are removed" test ! -e gen/public/net -a ! -e gen/private -a -e gen/public/mine.h

echo 'public_dir = "mylib"' > chgen.toml
printf '#include "private/a.h"\n#include "chgen_macros.h"\nPUB int a;\n' > src/main/a.c
run "a renamed folder" 0 "wrote gen/mylib/a.h"
printf '\nPUB DEFINE_LIST(int);\n' >> src/main/a.c; rm gen/mylib/a.h
run "errors stop everything" 1 "can't parse this declaration"
is "errors write nothing" test ! -e gen/mylib/a.h

new
run "init with a name" 0 "created" init mylib
is "the name is in the config" grep -q '^public_dir = "mylib" ' chgen.toml
new
run "init for an app" 0 "created" init --app
is "an app allows no PUB" grep -q '^allow_public = false ' chgen.toml
is "an app has no PUB macro" test "$(grep -c PUB gen/chgen_macros.h)" = 0
run "an app's config loads" 0 "" --check
new
for name in package private chgen_macros.h ../up a/b .hidden "" "a\"b" -x; do
    run "init rejects '$name'" 2 "can't be used as the public folder's name" init "$name"
done
is "a rejected init creates nothing" test -z "$(files)"
mkdir gen; echo 'int mine;' > gen/chgen_macros.h
run "init keeps an existing chgen_macros.h" 2 "gen/chgen_macros.h already exists" init
is "init changed nothing" test "$(files)" = "./gen ./gen/chgen_macros.h "

new; mkdir -p src/main
run "no config uses the defaults" 0 "wrote gen/chgen_macros.h"
"$bin" > /dev/null; cp gen/chgen_macros.h ../a; cp ../default.toml chgen.toml
run "the default config is the same" 0 "" --check
config() { printf "$1" > chgen.toml; run "config: ${1//$'\n'/ }" 2 "$2" --check; }
config 'allow_pubic = false' 'chgen.toml:1: error: unknown setting allow_pubic'
config '\n\nallow_public = no' 'chgen.toml:3: error: allow_public must be true or false'
config 'allow_public = trueish' 'unexpected text after the value of allow_public'
config 'allow_public' 'expected key = value'
config 'allow_public = true\nallow_public = true' 'chgen.toml:2: error: allow_public is set twice'
config '[dirs]' "sections aren't supported"
config 'public_dir = mylib' 'public_dir must be in double quotes'
config 'public_dir = "a/b"' 'public_dir must be a plain folder name'
config 'gen_dir = "../gen"' 'gen_dir must be a plain path inside the project'
config 'gen_dir = "/gen"' 'gen_dir must be a plain path inside the project'
config 'gen_dir = "."' 'gen_dir must be a plain path inside the project'
config 'gen_dir = ""' 'gen_dir must be a plain path inside the project'
config 'gen_dir = "src"' "source_dir and gen_dir can't be inside each other"
config 'gen_dir = "src/main/gen"' "source_dir and gen_dir can't be inside each other"
config 'public_dir = "package"' 'must be different'
config 'macros_header = "macros"' 'macros_header must be a plain file name ending in .h'
config 'macros_header = ".h"' 'macros_header must be a plain file name ending in .h'
config 'macros_header = "a/b.h"' 'macros_header must be a plain file name ending in .h'
config 'macros_header = "x.h"\npublic_dir = "x.h"' "macros_header can't have the same name as a folder"
echo 'macros_header = "chgenMacros.h"' > chgen.toml
run "a renamed macros header" 0 "wrote gen/chgenMacros.h"
is "the old macros header is removed" test ! -e gen/chgen_macros.h
printf 'gen_dir = "src/main2"\r\n# comment\r\n' > chgen.toml
run "similar folder names are fine" 0 "wrote src/main2/chgen_macros.h"

# source NAME INCLUDE...: a .c file whose headers include others, such as public/b.h:pub
source() {
    local name=$1 i; shift
    { echo "#include \"private/$name.h\""; echo '#include "chgen_macros.h"'
      for i in "$@"; do echo "#include \"${i%:*}\" // @${i#*:}"; done
      echo "PUB int $name;"; echo "PKG int ${name}_package;"; } > "src/main/$name.c"
}
new; mkdir -p src/main
source a public/b.h:pub; source b public/a.h:pub
run "a circular include" 0 "src/main/b.c:3:1: warning: circular include: public/a.h -> public/b.h -> public/a.h"
run "it is only a warning in check" 0 "warning: circular include" --check
is "one cycle gives one warning" test "$("$bin" 2>&1 | grep -c warning)" = 1
source b public/c.h:pub; source c public/d.h:pub; source d public/b.h:pub
run "a cycle further in" 0 "src/main/d.c:3:1: warning: circular include: public/b.h -> public/c.h -> public/d.h -> public/b.h"
source a package/b.h:pkg; source b package/a.h:pkg; source c; source d
run "a cycle of package headers" 0 "circular include: package/a.h -> package/b.h -> package/a.h"
source a public/b.h:pub public/c.h:pub; source b public/d.h:pub; source c public/d.h:pub; source d
is "a diamond is fine" test "$("$bin" 2>&1 | grep -c warning)" = 0
source a public/b.h:pub; source b package/a.h:pkg; source c package/a.h:pvt; source d
is "public and package headers don't mix" test "$("$bin" 2>&1 | grep -c warning)" = 0

run "help" 0 "usage:" --help
run "an unknown option" 2 "usage:" --chek
run "scan needs a file" 2 "usage:" scan
exit $fail
