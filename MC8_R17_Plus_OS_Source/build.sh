#!/bin/sh
set -eu
export LC_ALL=C
export PYTHONDONTWRITEBYTECODE=1
cd "$(dirname "$0")"
mkdir -p build
python3 weights.py
python3 -B transport/bind.py build
python3 -B mp314/bind.py build
gcc -m64 -std=gnu11 -mno-red-zone -ffreestanding -fno-builtin -fno-pie -fno-stack-protector -fno-asynchronous-unwind-tables -fno-strict-aliasing -Os -I. -c transport/port.c -o build/mt_port.o
objects="build/mpbind14.o build/mt.o build/mt_port.o"
for src in *.c; do
  obj="build/${src%.c}.o"
  gcc -m64 -DMC8_OPTICAL17 -DMC8_R11 -DMC8_NET13 -DMC8_AUDIO14 -mno-red-zone -march=x86-64 -fno-delete-null-pointer-checks -ffunction-sections -fdata-sections -ffreestanding -fno-pie -fno-stack-protector \
      -fno-builtin -fno-asynchronous-unwind-tables -fno-strict-aliasing -Os \
      -Werror=implicit-function-declaration -c "$src" -o "$obj"
  objects="$objects $obj"
done
as --64 entry.S -o build/entry.o
as --64 checkpoint.S -o build/checkpoint.o
ld -m elf_x86_64 --gc-sections -z noexecstack -T linker.ld build/entry.o $objects build/checkpoint.o -o build/kernel.elf
objcopy -O binary build/kernel.elf build/offline.bin
bytes=$(wc -c < build/offline.bin)
sectors=$(((bytes + 2047) / 2048))
test "$sectors" -le 2048 || { echo "Kernel exceeds 4 MiB payload window" >&2; exit 1; }
as --32 --defsym "PAYLOAD_SECTORS=$sectors" boot.S -o build/boot.o
ld -m elf_i386 -Ttext 0x8000 --oformat binary build/boot.o -o build/boot.bin
sh firmware/build.sh
python3 firmware/esp.py
python3 iso.py
python3 verify.py
test -f build/MC8_HEX_Data.img || python3 disk.py
sha256sum build/MC8_HEX_OS.iso build/MC8_HEX_Data.img > SHA256SUMS.new
mv -f SHA256SUMS.new SHA256SUMS
case "${MC8_REQUIRE_QEMU:-0}" in
    1) python3 tests/qemu_smoke.py ;;
    0) python3 tests/qemu_smoke.py --if-available ;;
    *) echo "MC8_REQUIRE_QEMU must be 0 or 1" >&2; exit 2 ;;
esac
