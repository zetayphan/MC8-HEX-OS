# MC-8 R17 Plus Solo VM

This source tree builds the Windows x64 Solo VM with the R17 desktop and the R19 system services. The guest kernel, virtual board, apps and local models are linked into a single executable. The native BIOS and UEFI build is distributed as a separate source archive.

Click the R17 badge or press **Ctrl+Alt+R** to open R19 tools. Select **R17 controls** to return. [Startup and disk migration](START_HERE.txt) explains the separate Personal disk and the two lab formats. See [release checks](TESTS.txt) for coverage and limits.

![R17 Plus opening desktop](screens/Home.png)

## Source map

| Area | Entry points |
| --- | --- |
| Direct boot and Windows host | `main.c`, `machine.inc`, `window.inc`, `disk.inc` |
| Guest OS and desktop | `guest/kernel.c`, `guest/display.c`, `guest/desktop14.inc` |
| Original Home and System Center | `guest/classic_home17.inc`, `guest/classic17.inc`, `guest/classic17_files.inc` |
| Classic F8 and assistant | `guest/legacy17_m12.inc`, `guest/m12view17.h`, `guest/legacy17_vxi.inc` |
| Expanded views | `guest/home14.inc`, `guest/center15.inc`, `guest/workbench18.inc`, `guest/m11panel15.inc` |
| Engines and storage | `guest/m11.c`, `guest/lab.c`, `guest/coach19.inc`, `guest/storage.c`, `x8wire19.inc` |

The default and expanded views share the same guest state. The classic grid uses the original 8-column numbering and the first 16 channels. An M12 node maps to M14 by multiplying its zero-based row by 32 and adding its column. The assistant, Studio, CSV writer and binary save path use that mapping. Classic saves hold only the visible grid. Use **M14 Lab** for full saves and before restoring an earlier run.

![Tools inside the R17 desktop](screens/R19-Tools.png)

## Rebuild

Run these commands from this directory on Linux x86-64 with Python 3.10 or newer, GCC and GNU binutils.

```sh
python3 -B build.py
sha256sum -c SHA256SUMS
```

The release used GCC 14.2.0, binutils 2.44 and Python 3.12.16. Another toolchain may produce different bytes. The source archive includes the trained weights, fonts and pinned decoder and transport libraries. It omits user data disks and generated object files. The build target is `out/MC8_R17_Plus_Solo.exe`.

## Implementation

1. **M14** uses 512 nodes with 64 signed Q16.16 channels. The C interface retains the M11 names. Run A and up to three controls share a clock. The 8,192-sample history grows in RAM as needed. A dense trace can add more than 1 GiB. Named runs store chip state and connections.
2. **VXi11** uses a 599,040-parameter quantized guide with 40 topics, a 31-intent classifier, the earlier VXi8 text model and deterministic desktop tools. Training scripts are under test and need NumPy, SciPy and scikit-learn only for retraining. Guide tests reproduce 120 training sequences. Code assistance uses bounded ASM templates and the Workbench parser.
3. **Home 4.0** stores widget layouts by desktop and reads earlier dock files. Dock previews are sampled from guest drawing operations, before other windows or dialogs obscure the view. VXi11 is excluded.
4. **System Center 4.0** shares one window across F1 through F12. Tests cover both keyboard shortcuts and mouse tabs. F10 filters session events and exports matching lines. F11 exposes disk growth and logical versus stored sizes.
5. **Development Studio 2.0** links the Lite editor, Studio, Terminal, Lab, Nexus, M14 and VXi11. [Workbench](sdk/Workbench.md) explains projects, independent source files, registers and breakpoints. The MC-8 ASM interpreter limits each run to 256 instructions and 2,048 ticks.
6. **X8** stores two compressed commits with SHA-256 checks over the uncompressed records. A 256 MiB disk can grow to 320 MiB. Growth adds spill space to both slots and preserves offsets. The logical record layout remains compatible with X7. Twenty rotating checkpoint files reuse unchanged blocks from five-generation groups. Keep the base files. The read-only migration path never writes to earlier profiles.
7. **App Center 2.0** provides a builder and runtime for declarative apps. See the [MCA SDK](sdk/README.md) for the five views, permissions, per-launch resource limits and seven examples.
8. **Graphics 2.0** keeps guest drawing in software. Optional Direct2D presents and scales the BGRA framebuffer on Windows. GDI handles default output and fallback. Guest resolution reaches 1920 by 1080.
9. **Security Center** manages separate local disks under a Windows sign-in, guest screen PINs, session access switches and package checks. Verify also exercises 30 app memory access checks. Vault uses per-user Windows DPAPI for saved payloads. Header metadata, user labels, separate exports and other profiles are unencrypted. Local accounts share one Windows identity. The host, board and guest share one trusted process.
10. **Solo VM 3.0** adds in-memory suspend, demand-allocated histories, sparse startup initialization, idle waits, disk management and an expanded [Android companion](companion/README.md). The phone client exchanges files manually.

## Tests

Run `sh check.sh` for a clean build and the guest, window, network, audio, graphics, system and PE checks. Additional dependencies include OpenSSL development headers and the OpenSSL command. FFmpeg with libmp3lame enables the optional MP3 browser test. For the additional JavaScript handler tests run `python3 -B companion/test_companion.py --node` with Node.js installed. The optional X7 media fixture uses the earlier matching disk builder described in test/audio14_media.py.

To test imports from earlier releases, build test host adapters from their own source trees with `python3 -B test/host.py /path/to/output`. Then run the following from the Plus source tree.

```sh
python3 -B test/host.py /tmp/plus-host
MC8_TEST_TOOLS=expanded python3 -B test/x8_19.py /tmp/plus-host /tmp/r17-host
python3 -B test/import19.py /tmp/plus-host /tmp/r19-host
```

The test adapter links the guest objects with simulated Windows services. `MC8_TEST_TOOLS` is only read by this adapter. It sends the same keys as a user to open the expanded controls or widgets. The screenshots in screens are guest framebuffer captures.

## Notices

The bundled MPEG decoder, notices and LGPL 2.1 terms are in guest/mp314. See [decoder build details](MP314.md). The transport libraries, trust roots and notices are in transport. Font attribution is in guest/assets/terminal-font-LICENSE.txt. The media and networking documents describe earlier subsystems retained in this release.
