# MC-8 HEX OS R17 Plus

[Download R17 Plus](https://github.com/zetayphan/MC8-HEX-OS/releases/tag/R17-Plus) · [Explore all 15 screenshots](https://mc8-hex-os-r17.z3t4yph4n.chatgpt.site/#screenshots) · [Quick start](solo17plus/START_HERE.txt) · [SHA-256 checksums](SHA256SUMS-Plus.txt)

MC-8 HEX OS comes in two editions. **Solo** runs the desktop in a single Windows 11 x64 app. The **native ISO** is for x86-64 systems with BIOS or UEFI. Both editions use the classic R17 desktop by default.

Click the **R17** badge or press **Ctrl+Alt+R** to open the new tools. In Solo, this menu is labeled **R19 tools**. Select **Expanded controls** to switch panels, or **R17 controls** to switch back. Choose **Home widgets** separately.

![Solo with Home widgets enabled, shortcuts to M14 Lab and App Center, and the live status panel](solo17plus/screens/Home-Widgets.png)

*The screenshot shows the optional widget layout in the Solo test environment. The host readings are simulated.*

## Choose a download

| File | Use it for |
| --- | --- |
| [Solo ZIP](https://github.com/zetayphan/MC8-HEX-OS/releases/download/R17-Plus/MC8_R17_Plus_Solo.zip) | **Recommended for Windows.** Extract the ZIP and open `MC8_R17_Plus_Solo.exe`. Includes the guide, SDK, examples, screenshots, and optional Android companion. |
| [Standalone EXE](https://github.com/zetayphan/MC8-HEX-OS/releases/download/R17-Plus/MC8_R17_Plus_Solo.exe) | Run the same Windows app without an installer or a separate disk image. |
| [Native ISO](https://github.com/zetayphan/MC8-HEX-OS/releases/download/R17-Plus/MC8_R17_Plus.iso) | Native x86-64 BIOS and UEFI edition. Use a copy of a compatible X7 data disk. |
| [Solo source ZIP](https://github.com/zetayphan/MC8-HEX-OS/releases/download/R17-Plus/MC8_R17_Plus_Solo_Source.zip) | Build Solo or supply the pinned dependencies for the native build. |
| [Native OS source ZIP](https://github.com/zetayphan/MC8-HEX-OS/releases/download/R17-Plus/MC8_R17_Plus_OS_Source.zip) | Build the kernel, boot code, drivers, desktop, and ISO. Get the Solo source ZIP as well. |

## Try the expanded tools

| Tool | What to try |
| --- | --- |
| [M14 Lab](solo17plus/screens/M14.png) | Explore 512 nodes with 64 channels each. Compare up to four runs, rewind through 8,192 samples, and export CSV data. |
| [VXi11](solo17plus/screens/VXi11.png) | Ask the offline assistant to plan an experiment, analyze M14, or draft MC-8 assembly code. |
| [Workbench](solo17plus/screens/Workbench.png) | Open F7, click a line to set a breakpoint, and step through a program while inspecting the registers. [Try the tutorial](solo17plus/sdk/Workbench.md). |
| [App Center](solo17plus/screens/AppCenter.png) | Review permissions, install an example, or build a declarative app using the [MCA SDK](solo17plus/sdk/README.md). |
| [File Explorer](solo17plus/screens/File-Explorer.png) | In Solo, open two folders side by side, select multiple files, and work with ZIP archives. |
| [Recovery](solo17plus/screens/Recovery.png) | In Solo, compare saved versions, make a copy, or enable optional autosave. Solo keeps 20 rotating recovery points. |

## Bring your work forward

Save files and experiments in the old version, choose **Save disk**, wait for confirmation, back up the disk, and close the app. On first launch, Solo can import one disk into its separate Personal profile. Check the path before confirming. Skipping all disks creates a new 256 MiB X8 volume.

- Solo converts an imported X7 copy to X8. Keep your original X7 disk for the native ISO and older releases.
- Save a full M14 run before restoring a classic M12 run. Restoring M12 resets values outside its smaller grid.
- Save chats and runs inside their apps. Then press **Ctrl+Alt+S** to save the disk. Autosave starts off.

## Source and release checks

- [Windows Solo source](solo17plus/) includes the host, guest, models, tests, and [Android companion](solo17plus/companion/README.md). See the [Solo build guide](solo17plus/README.md).
- [Native OS source](MC8_R17_Plus_OS_Source/) includes the BIOS and UEFI build. Follow its [build guide](MC8_R17_Plus_OS_Source/README.md) with the **original Solo source ZIP** linked above.
- The Windows executable is unsigned. The [Solo checks](solo17plus/TESTS.txt) used simulated Windows services. Live Windows, Android, and external AI providers remain unverified. The native release tests used simulated hardware and firmware. A full BIOS or UEFI boot remains unverified.

## Previous release

[Original R17 downloads](https://github.com/zetayphan/MC8-HEX-OS/releases/tag/R17) · [Original R17 source](solo17/) · [R17 guide](solo17/START_HERE.txt)
