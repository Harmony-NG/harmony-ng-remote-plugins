#!/bin/sh
# Builds bin/doom for the remote: doomgeneric (GPL-2.0) at the commit below, with
# src/doomgeneric_hng.c as its platform layer over ../../sdk.
#   CC=arm-buildroot-linux-uclibcgnueabi-gcc ./build.sh
#   ./build.sh host-test     the key and drawing checks (tests/test_doom.c) with the host's cc
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
cd "$HERE"
DG_REPO=https://github.com/ozkl/doomgeneric.git
DG_COMMIT=e257a09527062bfb986b6e5e0780839b6cbd5b71
DG="$HERE/build/doomgeneric"
if [ ! -f "$DG/.commit-$DG_COMMIT" ]; then
    rm -rf "$DG" && mkdir -p "$DG"
    git -C "$DG" init -q
    git -C "$DG" fetch -q --depth 1 "$DG_REPO" "$DG_COMMIT"
    git -C "$DG" checkout -q FETCH_HEAD
    touch "$DG/.commit-$DG_COMMIT"
fi
SRC="$DG/doomgeneric"
DEFS="-DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200 -DNORMALUNIX -DLINUX -D_DEFAULT_SOURCE"
INC="-I$HERE/../../sdk -I$SRC"
if [ "${1:-}" = "host-test" ]; then
    mkdir -p build
    ${HOSTCC:-cc} -O1 -Wall -Wextra $DEFS $INC -DHNG_DOOM_NO_MAIN -o build/test_doom tests/test_doom.c
    exec build/test_doom
fi
CC="${CC:-arm-buildroot-linux-uclibcgnueabi-gcc}"
# the engine, without the other platforms, the sound back ends and the networking
ENGINE=""
for f in "$SRC"/*.c; do
    case "${f##*/}" in
        doomgeneric_*|i_sdl*|i_allegro*|net_*|*_sdl.c) ;;
        *) ENGINE="$ENGINE $f" ;;
    esac
done
mkdir -p bin build/obj
OBJS=""
for f in $ENGINE src/doomgeneric_hng.c; do
    o="build/obj/$(basename "$f" .c).o"
    $CC -Os -w $DEFS $INC -ffunction-sections -fdata-sections -c "$f" -o "$o"
    OBJS="$OBJS $o"
done
$CC -static -Wl,--gc-sections $OBJS -lm -o bin/doom
${STRIP:-${CC%gcc}strip} bin/doom 2>/dev/null || true
ls -l bin/doom
