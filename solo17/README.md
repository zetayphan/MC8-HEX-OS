# MC-8 R17 Solo

This folder contains the Windows Solo VM source, including the MC-8 guest, desktop apps, host drivers, models, PE linker and tests. Read [START_HERE.txt](START_HERE.txt) for the Windows controls and migration steps.

## Rebuild

On Linux x86-64, install Python 3.10 or later, GCC and GNU binutils. From this folder, run the following commands.

```sh
python3 -B build.py
sha256sum -c SHA256SUMS
```

The release was built with GCC 14.2.0, GNU binutils 2.44 and Python 3.12.16. A different toolchain can change the executable bytes. The build writes `out/MC8_R17_Solo.exe`. The archive omits generated objects and personal disks.

## Test

Run `sh check.sh` for the build, host simulations, PS/2 input, window lifecycle, guest storage, media, M12, file transfers, Home, VXi9, recovery, browser fixtures and executable checks. These tests use OpenSSL development headers and the OpenSSL command line. The optional MP3 cases require FFmpeg with libmp3lame.

The fixtures use disposable profiles, a simulated clock, host-call substitutes and local test endpoints. The test adapter links the guest objects into a Linux test process. It does not run the PE file on Windows. See [TESTS.txt](TESTS.txt) for results and remaining checks.

The additional migration test accepts two compiled test hosts. From each version's source directory, build it first and use `python3 -B test/host.py /path/to/host` with a separate output path for each release. In R17, run `python3 -B test/migrate17.py /path/to/R16-host /path/to/R17-host`. The optional media disk test uses `python3 -B test/audio14_media.py /path/to/MC8_HEX_OS_R16` for the compatible X7 disk builder.

## Implementation notes

- The M12 implementation retains M11 symbol names for compatibility. R16 imports map the original grid and zero-fill new channels and nodes.
- VXi9 retains the VXi8 text checkpoint and adds a quantized navigation model and desktop tools. The embedded navigation weights are in `guest/intent17.inc`. The optional training script uses NumPy and scikit-learn. Normal builds need neither. The WinHTTP path in `guest/provider17.c` requires a separately approved request.
- The board and guest share one Windows process. The host file bridge only accepts files chosen through a Windows dialog. The X7 image, saved conversations, automatic snapshots and pre-restore backups are local plain data.
- Legacy audio, network and media documents describe the inherited subsystems. The R17 quick-start guide takes precedence for UI and version-specific details.

## Third-party components

The decoder input, notices and LGPL 2.1 terms are under `guest/mp314`. See [MP314.md](MP314.md) for binding and rebuild information. The TLS build inputs, trust roots and notices are under `transport`. The font attribution is in `guest/assets/terminal-font-LICENSE.txt`.

## Guest display captures

The files under `screens` are framebuffer captures from the test adapter. The Home indicators show simulated host measurements.
