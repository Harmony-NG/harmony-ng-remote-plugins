#!/bin/sh
# Builds bin/bt-pair for the remote (static, with ../../sdk), or build/bt-pair-host for the SDK's emulator.
#   CC=arm-buildroot-linux-uclibcgnueabi-gcc ./build.sh
#   ./build.sh host
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
cd "$HERE"
INC="-I$HERE/../../sdk"
if [ "${1:-}" = "host" ]; then
    mkdir -p build
    ${HOSTCC:-cc} -O2 -Wall -Wextra $INC src/bt_pair.c -o build/bt-pair-host
    exit 0
fi
CC="${CC:-arm-buildroot-linux-uclibcgnueabi-gcc}"
mkdir -p bin
$CC -static -Os -Wall -Wextra $INC src/bt_pair.c -o bin/bt-pair
${STRIP:-${CC%gcc}strip} bin/bt-pair 2>/dev/null || true
ls -l bin/bt-pair
