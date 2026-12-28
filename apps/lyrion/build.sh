#!/bin/sh
# Builds bin/lyrion for the remote (static, with ../../sdk), or build/lyrion-host for the emulator in tests/.
#   CC=arm-buildroot-linux-uclibcgnueabi-gcc ./build.sh
#   ./build.sh host         build/lyrion-host and build/hng_emu
#   ./build.sh host-test    works the app in the emulator, with a stand-in for the Hub
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
cd "$HERE"
INC="-I$HERE/../../sdk -I$HERE/../common"
if [ "${1:-}" = "host" ]; then
    mkdir -p build
    ${HOSTCC:-cc} -O2 -Wall -Wextra $INC src/lyrion.c ../common/jpeg.c -o build/lyrion-host -lm
    ${HOSTCC:-cc} -O2 $INC ../common/tests/hng_emu.c -o build/hng_emu
    exit 0
fi
if [ "${1:-}" = "host-test" ]; then
    exec python3 tests/test_app.py build/test
fi
CC="${CC:-arm-buildroot-linux-uclibcgnueabi-gcc}"
mkdir -p bin
$CC -static -Os -Wall -Wextra -ffunction-sections -fdata-sections -Wl,--gc-sections $INC src/lyrion.c ../common/jpeg.c -o bin/lyrion -lm
${STRIP:-${CC%gcc}strip} bin/lyrion 2>/dev/null || true
ls -l bin/lyrion
