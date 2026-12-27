#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
gcc -no-pie -I. -DMC8_TEST_TABLES -fno-builtin -ffunction-sections -fdata-sections -Wl,--gc-sections -O2 tests/tables.c memory.c address.c exec.c -o build/check-tables
build/check-tables
echo "PASS four-level page tables, high framebuffer, NX, ELF64 bounds, partial allocations and 2,048 process lifecycles"
