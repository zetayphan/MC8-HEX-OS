#!/bin/sh
set -eu
gcc -m64 -ffreestanding -fno-builtin -fno-stack-protector -mno-red-zone -fno-asynchronous-unwind-tables -fshort-wchar -fpie -fno-ident -fno-strict-aliasing -Os -I. -maccumulate-outgoing-args -c firmware/efi.c -o build/efi.o
as --64 firmware/payload.S -o build/payload.o
# A loader honoring PreferredImageBase must not occupy the kernel reservation.
ld -mi386pep --subsystem 10 --entry efi_main --image-base 0x18000000 --enable-reloc-section --no-insert-timestamp -s build/efi.o build/payload.o -o build/BOOTX64.EFI
