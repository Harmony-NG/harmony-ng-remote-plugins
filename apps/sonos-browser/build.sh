#!/bin/sh
set -eu
cd "$(dirname "$0")"
if [ "${1:-}" = host-test ] || [ "${1:-}" = host ]; then
    mkdir -p build
    "${HOSTCC:-cc}" -O2 -Wall -Wextra -I../../sdk src/browser.c -o build/browser
    if [ "$1" = host-test ]; then python3 -B -m unittest discover -v -s tests; fi
else
    mkdir -p bin
    "${CC:-arm-buildroot-linux-uclibcgnueabi-gcc}" -static -Os -s -Wall -Wextra -I../../sdk src/browser.c -o bin/sonos-browser
fi
