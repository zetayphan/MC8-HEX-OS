# MC-8 Companion for R17 Plus

Use an Android browser to edit text, keep notes and inspect exported M14 runs offline. The MC-8 virtual machine runs separately on Windows. Files move between devices when you choose to transfer them.

## Start in Termux

1. Extract this folder on the phone. Open Termux in the directory containing `start.sh`.
2. If needed, install Python once with `pkg install python`.
3. Run `sh start.sh` and keep that Termux session open.
4. Open [http://127.0.0.1:8180/](http://127.0.0.1:8180/) in a browser on the phone.

For a busy port, run `sh start.sh --port 8181` and use the address it prints. Press Ctrl+C in Termux to stop the server. You can keep the previous browser page open. To reload the page, start the server again.

## Edit and exchange files

- **Editor** opens UTF-8 text up to 256 KiB. Editing normalizes line endings. Use short, plain ASCII text below 32,768 bytes for the Solo text editor.
- **Save here** stores text in this browser profile on the current port. Open **Library** to edit or delete saved copies. The browser may clear local data. Keep a separate download of important work. Browser copies are unencrypted.
- **Download** creates a local file. Move it to Windows, choose **F2 → Import** in Solo, then **Save disk**. To return a file to Android, use **F2 → Export** to create a new file on Windows. Transfer it to Android and tap **Open file**.
- **M14 lab** accepts complete 131,856-byte M14 binary runs and full 32,768-row M14 CSV exports. In Solo, open **F8 → Saved runs**. Save a slot or select **Export CSV**. Under **F2 → m14**, select the resulting file and use **Export**. The binary preserves link configuration. CSV contains numerical data only.
- Tap a node for the raw and decimal values of all 64 channels. The heatmap uses each node's largest absolute channel value. Tap **Peak** to jump to the most active node. R18 M13 binary and CSV files also open with their original grid dimensions. Binary inspection is read-only. **Pin reference** holds one run in memory. Open a second run of the same type, then tap **Difference** to see the signed change on each channel. CSV downloads preserve the current original run. **Download CSV** exports every raw value. **Try sample data** generates a demonstration wave.

The Python server listens only on the device's IPv4 loopback address and serves three fixed static resources. The browser reads the selected files directly. There is no upload route, external provider, remote command interface or automatic sync. No browser account is required.

## Verify a copy

Run `python3 -B test_companion.py` to check the local server. Developers with Node 18 or later can add `--node` for the in-memory UI handler tests. The optional `--browser` suite requires Playwright and Chromium. Add `--run-file PATH` to either extended test to check a real M14 export instead of a fixture. These developer tools are optional for normal use.
