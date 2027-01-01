#!/bin/sh
# Builds VIModLoader with the changes in fixes/ and openleonida.patch:
# build.sh <folder to work in> <file to make> <folder of the menu on the console>
set -eu

here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1" "$(dirname "$2")"
work=$(cd "$1" && pwd)
out=$(cd "$(dirname "$2")" && pwd)/$(basename "$2")
log=$work/build.log

fail() {
    echo "vimodloader: $1" >&2
    exit 1
}

llvm=${LLVM18:-$(brew --prefix llvm@18 2>/dev/null || echo /usr/lib/llvm-18)}
[ -x "$llvm/bin/clang" ] || fail "it needs LLVM 18: brew install llvm@18, or LLVM18=<folder>, or VIMODLOADER=0 to build without it"
[ -d "${PS5_PAYLOAD_SDK:-}" ] || fail "it needs PS5_PAYLOAD_SDK"

rm -rf "$work/source"
mkdir -p "$work/source" "$work/objects"
git -C "$here/source" archive HEAD | tar -x -C "$work/source"

# Without the ceiling, git would look for these files in the repository around them, and change nothing.
for patch in "$here"/fixes/*.patch "$here/openleonida.patch"; do
    [ -f "$patch" ] || continue
    GIT_CEILING_DIRECTORIES=$work git -C "$work/source" apply "$patch" ||
        fail "$(basename "$patch") does not fit this version of VIModLoader"
done

echo "#define MENU_FOLDER \"$3\"" > "$work/source/payload/menu_folder.h"

# What it downloads stays for the next build, until it wants other versions.
downloads=$work/downloads-$(cksum < "$work/source/dependencies.sh" | cut -d ' ' -f 1)
mkdir -p "$downloads/ref" "$downloads/mods"
ln -s "$downloads/ref" "$downloads/mods" "$work/source/"
sh "$work/source/dependencies.sh" > "$log" 2>&1 || { tail -n 20 "$log" >&2; fail "its downloads failed"; }

# On a Mac, clang adds the headers of the Mac itself, also when it builds for the console. An empty folder in their
# place goes first, so that a folder that the build names still counts.
mkdir -p "$work/no-headers"
export CCC_OVERRIDE_OPTIONS="# ^--sysroot=$work/no-headers"

# The options of the make that runs this are not meant for the other one.
unset MAKEFLAGS MFLAGS MAKELEVEL
LLVM_CONFIG=$llvm/bin/llvm-config make -C "$work/source" PS5_PAYLOAD_SDK="$PS5_PAYLOAD_SDK" TMPDIR="$work/objects" \
    >> "$log" 2>&1 || { grep -n 'error' "$log" | tail -n 20 >&2; fail "the build failed: $log"; }

cp "$work"/source/out/consola/vimodloader/*.elf "$out"
