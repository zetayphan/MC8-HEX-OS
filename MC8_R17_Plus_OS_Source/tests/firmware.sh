#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
gcc -I. -fno-builtin -ffunction-sections -fdata-sections -Wl,--gc-sections -O2 -fshort-wchar -maccumulate-outgoing-args tests/firmware.c video.c -o build/check-efi
build/check-efi
echo "PASS UEFI 4 MiB copy, 4 MiB + 1 refusal, map retry and handoff guards"
echo "PASS mocked UEFI GOP calls, padded memory descriptors, 16/24/32-bit scanout and pitch guards"
