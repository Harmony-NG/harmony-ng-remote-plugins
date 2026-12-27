#!/bin/sh
# Builds bin/blocks for the remote (static, with ../../sdk), or build/blocks-host for the SDK's emulator.
#   CC=arm-buildroot-linux-uclibcgnueabi-gcc ./build.sh
#   ./build.sh host
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
cd "$HERE"
INC="-I$HERE/../../sdk"
if [ "${1:-}" = "host" ]; then
    mkdir -p build
    ${HOSTCC:-cc} -O2 -Wall -Wextra $INC src/blocks.c -o build/blocks-host
    exit 0
fi
CC="${CC:-arm-buildroot-linux-uclibcgnueabi-gcc}"
mkdir -p bin
$CC -static -Os -Wall -Wextra $INC src/blocks.c -o bin/blocks
${STRIP:-${CC%gcc}strip} bin/blocks 2>/dev/null || true
ls -l bin/blocks
