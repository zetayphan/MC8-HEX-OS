#!/bin/sh
# Cross-build and verify the released guest and VM on Linux x86-64.
set -eu
cd "$(dirname "$0")"
export LC_ALL=C.UTF-8
python3 -B build.py
python3 -B toolchain/check.py
python3 -B test/nic13.py
python3 -B test/audio14.py
gcc -DMC8_CPU_TEST -ffreestanding -O2 -ffunction-sections -fdata-sections \
    -Wl,--gc-sections -Iguest cpu.c probes.S cpu_test.c guest/address.c \
    guest/syscalls.c guest/exec.c guest/desktop.c -o obj/cpu_check
./obj/cpu_check
gcc -std=gnu11 -fshort-wchar -O2 test/window_test.c -o obj/window_check
./obj/window_check
gcc -std=gnu11 -mabi=ms -fno-builtin -O2 test/present19.c -o obj/present_check
./obj/present_check
python3 -B -u test/accept.py --frame
python3 -B test/m14.py
python3 -B test/guide18.py
unset MC8_TEST_TOOLS
python3 -B test/classic.py
python3 -B test/switch.py
export MC8_TEST_TOOLS=expanded
python3 -B test/workbench18.py
python3 -B test/studio19.py
python3 -B test/vxi11.py
MC8_TEST_TOOLS=widgets python3 -B test/home19.py
python3 -B test/system19.py
python3 -B test/x8_19.py
python3 -B companion/test_companion.py
python3 -B test/flows17.py
python3 -B test/assistant17.py
python3 -B test/provider17.py
gcc -fno-builtin -Iguest -Os -Wall test/files17.c guest/blob.c guest/ramfs.c -o obj/files_test17
./obj/files_test17
python3 -B test/files17_flow.py
python3 -B test/limits17.py
python3 -B test/explorer18.py
python3 -B test/store18.py
python3 -B test/recovery17.py
unset MC8_TEST_TOOLS
python3 -B -u test/audio14_guest.py
python3 -B -u test/nic13_browser.py
if command -v ffmpeg >/dev/null 2>&1 && ffmpeg -v error -encoders 2>/dev/null | grep -q libmp3lame; then
    python3 -B -u test/audio14_browser.py --mp3
    if test -f ../MC8_HEX_OS_R18/tools/data_disk.py; then
        python3 -B -u test/audio14_media.py ../MC8_HEX_OS_R18
    fi
else
    python3 -B -u test/audio14_browser.py
    echo "Optional synthetic MP3 integration tests require FFmpeg with libmp3lame."
fi
python3 -B test/pecheck.py
