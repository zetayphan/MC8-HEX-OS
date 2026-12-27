# MC-8 R14 sound guide

Open **Sound** in the launcher, click the volume indicator on the desktop or press **Alt+1** and enter `audio` in OS Lite. The Sound window shows playback levels, channel controls and recording status. The following examples use the Lite prompt. Enter one line at a time.

## Check output

Start with a low host volume. Try this short test before making a recording.

~~~text
audio status
audio volume 25
audio test
~~~

Listen for a one-second 440 Hz reference tone. Try `audio mute`, repeat the test and then use `audio unmute`. The meters show the guest mix. They cannot tell whether sound reached the host speakers.

| Edition | Device setup |
| --- | --- |
| Windows 11 x64 Solo | Select working default output and input devices in Windows. The standalone EXE uses WinMM. Allow microphone access for desktop apps if you want to record. Use `audio off` and `audio on` after changing devices. |
| Bootable ISO | Provide Intel HD Audio with a duplex codec or Intel ICH AC’97. The launchers request HDA by default. Set `MC8_CARD=ac97` for AC’97 or `MC8_CARD=off` for silent use. The VM host must route playback and input to a working audio backend. VNC alone does not carry the sound. |

On the ISO, `audio device auto` tries HDA first and then AC’97. Use `audio device hda` or `audio device ac97` to request a particular driver. The drivers target simple analog paths on virtual hardware. A device can support playback without capture. The desktop can work without an audio device.

## Mix and play

The kernel generates a startup sound and short confirmations for a successful disk save or completed recording. The mixer combines local file, browser and system audio at 48 kHz in 16-bit stereo. When both media channels play at once, at most one can decode an MP3. Heavy desktop work can interrupt playback. Output buffers can briefly retain earlier samples when a control changes.

| Task | Example |
| --- | --- |
| Adjust levels from 0 to 100 | `audio volume 35`, `audio local 70`, `audio web 80`, `audio system 60` |
| Preview the cues | `audio startup` and `audio notify` |
| Suppress or restore confirmations for this session | `audio alerts off` and `audio alerts on` |
| Generate a test WAV in RAM | `audio sample tone.wav` |
| List and play local media | `audio files`, then `audio play tone.wav` or `audio play file.mp3` |
| Control both media channels | `audio pause`, `audio resume` and `audio stop`. Stop also finishes an active recording. |
| Play a downloaded audio file | Wait for the download to finish, then enter `web play`. Use `web pause` and `web stop` for the browser channel. |

Use trusted media. The decoder and parsers run with the guest kernel's privileges. R14 accepts integer PCM WAV at 8, 16, 24 or 32 bits, one or two channels and 8–96 kHz. It supports mono and stereo MPEG Layer III at standard rates from 8 to 48 kHz. Each local or web file can be up to 8,192,000 bytes, subject to available memory and storage. See the [MP3 notes](MP314.md) for format and library details.

## Record and keep a clip

Use a fresh name and headphones. Recording starts only on request. The desktop shows **REC** while recording. Muting playback leaves capture active.

1. Enter `audio record clip.wav 5` and speak for five seconds. Wait for the recording to finish.
2. Enter `audio play clip.wav` or `audio last` to review the take.
3. If you want to keep it, type `!save` and wait for **SAVED TO MC8 DISK**. The ISO needs a writable MC-8 data disk. Solo normally creates one in the Windows profile.

Recordings are 48 kHz mono 16-bit PCM WAV. Choose 1–60 seconds, or omit the duration for 10 seconds. Use `audio finish` to end a take early. Use `audio discard` to drop an active or pending take. It leaves completed files intact. If the take cannot be stored, address the storage problem and use `audio save new.wav` to retry under a fresh name. A guest disk save writes the workspace, including recordings, in unencrypted form. Backups include those files too.

## Browser and file transfer

Open a direct WAV or MP3 URL with `browse` or select an audio link on a trusted static page. The browser downloads the complete response before playback. It ignores autoplay. Use `web save new.wav` or `web save new.mp3` to keep a matching copy in guest memory. Use `!save` for disk persistence. For an offline check, create the test WAV above, enter `web open tone.wav` and then `web play`. See the [browser guide](BROWSER_R13.md) for response requirements.

To import your own files, place them in a folder named `incoming`. From the optical source folder in the kit, run `python3 tools/data_disk.py create work.img incoming --split`. This creates a fresh X7 disk. Use a copy in your VM. After a disk save and full shutdown, export from the active disk with `python3 tools/data_disk.py extract work.img recovered --join`, substituting the actual disk path. Never use the tool on a live VM disk.

## Verification limits

The included tests use simulated device registers, synthetic PCM, local web servers and simulated Windows audio services. They check transfer, decoding, mixing, recording and saved bytes. Testing on a live Windows desktop, an emulator with host audio, or a physical PC remains outstanding.
