#!/usr/bin/env bash
# Vendors the zod-corelib amalgam (zod.c zod.h zod.hpp zod_cpp.cpp) into thirdparty/zod-corelib.
#
#   misc/scripts/vendor-corelib.sh                  committed HEAD of ../zod-corelib
#   misc/scripts/vendor-corelib.sh --ref v1.2       another ref
#   misc/scripts/vendor-corelib.sh --worktree       uncommitted files too
#   misc/scripts/vendor-corelib.sh --corelib DIR    corelib checkout (or set ZOD_CORELIB)
#   misc/scripts/vendor-corelib.sh --dest DIR       target directory
#
# The amalgam is compiled (syntax only) before the target is touched, so a broken
# corelib never replaces a working copy.
set -euo pipefail

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
corelib=${ZOD_CORELIB:-$root/../zod-corelib}
dest=$root/thirdparty/zod-corelib
ref=HEAD
worktree=0

CC=${CC:-cc}
CXX=${CXX:-c++}
OWNED_FILES=(zod.c zod.h zod.hpp zod_cpp.cpp LICENSE VERSION)

usage() {
    sed -n '2,10p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
}

die() {
    echo "vendor-corelib: $*" >&2
    exit 1
}

while [ $# -gt 0 ]; do
    case $1 in
        --ref)
            [ $# -ge 2 ] || die "--ref needs a value"
            ref=$2
            shift 2
            ;;
        --worktree)
            worktree=1
            shift
            ;;
        --corelib)
            [ $# -ge 2 ] || die "--corelib needs a value"
            corelib=$2
            shift 2
            ;;
        --dest)
            [ $# -ge 2 ] || die "--dest needs a value"
            dest=$2
            shift 2
            ;;
        -h | --help)
            usage
            exit 0
            ;;
        *)
            die "unknown argument: $1"
            ;;
    esac
done

corelib=$(cd "$corelib" 2>/dev/null && pwd) || die "corelib not found"
[ -f "$corelib/scripts/amalgamate.py" ] || die "$corelib has no scripts/amalgamate.py"
git -C "$corelib" rev-parse --git-dir >/dev/null 2>&1 || die "$corelib is not a git checkout"
command -v python3 >/dev/null || die "python3 is required"

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/src" "$work/out"

if [ "$worktree" -eq 1 ]; then
    tar -C "$corelib" -c include src LICENSE | tar -x -C "$work/src"
    rev=$(git -C "$corelib" rev-parse --short HEAD)+worktree
else
    git -C "$corelib" archive "$ref" include src LICENSE | tar -x -C "$work/src"
    rev=$(git -C "$corelib" rev-parse --short "$ref")
fi

python3 "$corelib/scripts/amalgamate.py" "$work/src" "$work/out" >/dev/null
cp "$work/src/LICENSE" "$work/out/"

"$CC" -std=c99 -fsyntax-only -I"$work/out" "$work/out/zod.c" ||
    die "zod.c does not compile ($rev)"
"$CXX" -std=c++11 -fsyntax-only -I"$work/out" "$work/out/zod_cpp.cpp" ||
    die "zod_cpp.cpp does not compile ($rev)"

printf 'zod-corelib %s\n%s\n' "$rev" "$(date -u +%Y-%m-%dT%H:%M:%SZ)" >"$work/out/VERSION"

mkdir -p "$dest"
for name in "${OWNED_FILES[@]}"; do
    rm -f "${dest:?}/$name"
    cp "$work/out/$name" "$dest/$name"
done

echo "vendored zod-corelib $rev into $dest"
