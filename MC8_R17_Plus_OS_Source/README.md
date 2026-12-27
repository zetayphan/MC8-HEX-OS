# MC-8 HEX OS R17 Plus

This is the native BIOS and UEFI source for the x86-64 operating system. It contains the boot code, kernel, drivers, desktop, applications, model data, build scripts and tests. The separate Solo source includes the Windows host and its own build of the guest.

## Using the desktop

The guest opens with R17 controls. Press **Ctrl+Alt+R** or select **R17** next to HEX OS to open the additional tools. Choose **R17 controls** in that menu to return. Use the **Advanced controls** option to switch in place.

- F2 opens ASM files in Workbench and MCA packages in App Center in the advanced view. F3 inspects memory and F5 manages jobs.
- F7 provides a debugger and a project workspace. App Center builds and installs declarative packages.
- F8 offers M14, including 32,768 values, directed links, comparisons, rewind and sequenced pulses. RAM history can hold up to 8,192 samples. When the trace buffer fills, it drops the oldest complete frames.
- The classic M12 inspector uses the same simulation. Classic runs and CSV files cover the upper-left 8 by 8 grid and channels 0 through 15. Save the full M14 run before restoring an M12 run, which resets state outside the classic grid.
- VXi9 uses the newer VXi11 offline engine. Use VXi11 from the menu for plans, memory and ASM assistance.
- F10 filters and exports session events. F12 compares prior files and can save a separate copy. X7 uses two on-disk generations and up to three in-memory session checkpoints.

This edition uses the original 72 MiB X7 disk with 4,096 records. Use a **copy** of a compatible X7 image or a new blank disk created by the build. Keep X8 images with Solo. The native build excludes the Solo widgets, X8, the Windows host and its clipboard, profiles, Vault, Direct2D, hosted AI providers and other host-specific integrations.

## Code map

- Boot and kernel entry are in `boot.S`, `firmware/efi.c`, `entry.S` and `kernel.c`.
- The R17 interface is in `display.c`, `desktop14.inc`, `home17.inc`, `center15.inc` and `center17.inc`.
- The M14 engine is in `m11.c`. See `m12view17.h` for classic coordinates, `legacy17_m12.inc` for the original controls and `m14trace.inc` for history.
- VXi11 uses `lab.c`, `assistant17.inc`, `guide18.inc` and `coach19.inc`.
- The IDE, App Center and disk services include `workbench18.inc`, `store18.inc`, `storage.c`, `ata.c` and `recovery17.inc`.

## Rebuild

The source ZIP is text-only. For a local build use Linux x86-64 with Python 3.10+, GCC and GNU binutils supporting i386, x86-64 and i386pep. The release used GCC 14.2.0, binutils 2.44 and Python 3.12.16. Different tools can produce different bytes.

Place the Solo source ZIP next to the extracted native directory. Inside the native directory run the following commands.

```sh
python3 -B prepare.py ../MC8_R17_Plus_Solo_Source.zip
sh build.sh
sha256sum -c R17_Plus.sha256
```

Preparation copies only the four pinned external libraries and public certificate bundle, checking the size and SHA-256 of each. The original R17 Solo source ZIP is also compatible. The Windows host is never compiled or run by these commands. A fresh build creates `build/MC8_HEX_OS.iso` and a blank `build/MC8_HEX_Data.img`. Existing data images are preserved and may differ from the blank checksum.

## Checks

```sh
sh tests/firmware.sh
sh tests/tables.sh
sh tests/optical17.sh
sh tests/linked.sh --protected
sh tests/linked.sh --plus17
```

The tests exercise the linked guest with simulated hardware and firmware. QEMU was unavailable for the release build. A full BIOS or UEFI boot remains unverified. A separate QEMU smoke test can run during the build when the emulator is installed.
