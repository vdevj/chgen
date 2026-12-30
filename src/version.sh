#!/bin/sh
# Writes a header with the commit, branch and commit time that chgen is built from.
# Leaves the file alone if nothing changed. Usage: src/version.sh OUTPUT
root=$(cd "$(dirname "$0")/.." && pwd -P) || exit 1
export GIT_OPTIONAL_LOCKS=0

# Filled in by git archive, which also makes GitHub's source downloads.
archive='$Format:%h (%cs)$'

version="(unknown version)"
case $archive in
'$'*)
    # The copy of chgen could be inside another project's repository.
    if [ "$(git -C "$root" rev-parse --show-toplevel 2>/dev/null)" = "$root" ] &&
        commit=$(git -C "$root" describe --tags --always --dirty 2>/dev/null); then
        branch=$(git -C "$root" symbolic-ref --short -q HEAD)
        time=$(git -C "$root" -c log.showSignature=false log -1 --format=%cd \
            --date=format:'%Y-%m-%d %H:%M')
        version="$commit (${branch:+$branch, }$time)"
    fi
    ;;
*) version=$archive ;;
esac

line="#define CHGEN_VERSION \"$(printf %s "$version" | tr -d '"\\')\""
[ -f "$1" ] && [ "$(cat "$1")" = "$line" ] || printf '%s\n' "$line" > "$1"
