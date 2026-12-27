#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
# Test only the locally generated image and its matching symbol map.
python3 -B verify.py >/dev/null
symbol(){ nm build/kernel.elf | awk -v name="$1" '$3==name {print "0x"$1}'; }
gcc -fPIE -pie -Wall -O2 -DENTRY="$(symbol offline_main)" -DRO_START="$(symbol __ro_start)" \
    -DTRAP11="$(symbol trap_handle)" -DBSS_END="$(symbol __bss_end)" -DRO_END="$(symbol __ro_end)" -DLEN="$(wc -c < build/offline.bin)" tests/optical17.c -o build/optical17
exec build/optical17
