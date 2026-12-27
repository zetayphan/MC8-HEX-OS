# MC-8 HEX OS

MC-8 R17 Solo runs the MC-8 desktop in a single Windows 11 x64 app. Set up three workspaces, explore M12 simulations, and use the local VXi9 assistant to find files or check results.

[Download R17](https://github.com/zetayphan/MC8-HEX-OS/releases/tag/R17) · [Website and screenshots](https://mc8-hex-os-r17.z3t4yph4n.chatgpt.site/) · [Quick start](solo17/START_HERE.txt)

![MC-8 R17 Home showing pinned apps, a twilight lake scene, and the system status panel](solo17/screens/Home.png)

*The R17 test environment supplied this screenshot. Home shows simulated host readings.*

## Get started

1. Download `MC8_R17_Solo.zip` from the [R17 release](https://github.com/zetayphan/MC8-HEX-OS/releases/tag/R17) and extract it.
2. Open `MC8_R17_Solo.exe`. You can also use the standalone EXE. Solo runs without an installer, an ISO, or a separate disk image.
3. For a fresh start, skip any disks offered on first launch. To import an R16 disk, save it and close R16 first. Confirm the path before letting Solo copy it.
4. Look for **Disk on**. Press **Ctrl+Alt+S** to save your disk and wait for confirmation before exiting. There is no timed autosave.

The app is unsigned. The [release checks](solo17/TESTS.txt) used simulated Windows services on Linux. The disk, backups, and saved chats are unencrypted.

## Explore R17

| Screen | Shortcut | What to try |
| --- | --- | --- |
| [Home](solo17/screens/Home.png) | Ctrl+Alt+H | Rearrange pinned apps and choose a scene for each desktop. |
| [VXi9](solo17/screens/VXi9.png) | Ctrl+Alt+I | Ask about an M12 node or summarize a local text file. |
| [M12](solo17/screens/M12.png) | Ctrl+Alt+8 | Compare snapshots, rewind up to 1,024 states, and export CSV data. |
| [Files](solo17/screens/Files.png) | F2 from Home | Import or export a Windows file and restore deleted items from the Bin. |
| [Recovery](solo17/screens/Recovery.png) | F12 from Home | Review your last three disk saves or make a backup. |

## Build and test

The [Solo source directory](solo17/) contains the guest, Windows host, toolchain, and tests. See the [build instructions and third-party notices](solo17/README.md) for requirements. The release also includes the original source ZIP, HEX OS ISO, blank X7 data disk, and SHA-256 checksums.
