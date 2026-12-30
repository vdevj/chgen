#!/usr/bin/env bash
# Tests src/version.sh in small repositories. Usage: tests/version.sh
set -uo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
fail=0
export GIT_CONFIG_GLOBAL=/dev/null GIT_AUTHOR_DATE='2026-01-02T03:04:05Z' GIT_COMMITTER_DATE='2026-01-02T03:04:05Z'
g() { git -c user.name=t -c user.email=t@example.com "$@"; }
has() { # name, regular expression, folder
    local out; "$3/src/version.sh" "$tmp/v.h"; out=$(cat "$tmp/v.h")
    if [[ $out =~ ^"#define CHGEN_VERSION "\"$2\"$ ]]; then echo "ok    $1"
    else echo "FAIL  $1: $out"; fail=1; fi
}
r=$tmp/repo
mkdir -p "$r/src"; cp "$root/src/version.sh" "$r/src/"; cp "$root/.gitattributes" "$r/"
has "no repository" '\(unknown version\)' "$r"
g -C "$r" init -q -b main; g -C "$r" add -A; g -C "$r" commit -qm one
time='2026-01-02 03:04'
has "commit, branch and time" "[0-9a-f]{7,} \(main, $time\)" "$r"
touch -d 2020-01-01 "$tmp/v.h"; "$r/src/version.sh" "$tmp/v.h"
if [ "$(date -r "$tmp/v.h" +%Y)" = 2020 ]; then echo "ok    not rewritten"; else echo "FAIL  rewritten"; fail=1; fi
echo '# x' >> "$r/src/version.sh"
has "uncommitted changes" "[0-9a-f]{7,}-dirty \(main, $time\)" "$r"
g -C "$r" checkout -q -- src; g -C "$r" tag v0.1.0
has "tag" "v0.1.0 \(main, $time\)" "$r"
g -C "$r" checkout -q --detach
has "no branch" "v0.1.0 \($time\)" "$r"
mkdir "$tmp/archive"; g -C "$r" archive HEAD | tar -x -C "$tmp/archive"
has "source download" '[0-9a-f]{7,} \(2026-01-02\)' "$tmp/archive"
mkdir -p "$r/vendor/chgen/src"; cp "$root/src/version.sh" "$r/vendor/chgen/src/"
has "inside another repository" '\(unknown version\)' "$r/vendor/chgen"
exit $fail
