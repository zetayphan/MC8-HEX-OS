#!/usr/bin/env python3
"""Boot twice under QEMU with disposable media, COM1 and PS/2 input via QMP.

The test is strict unless --if-available is given and QEMU cannot be found.
The temporary disk starts blank even if the source disk contains saved files.
"""
import argparse
from contextlib import contextmanager
import json
import os
from pathlib import Path
import queue
import re
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

ROOT = Path(__file__).resolve().parents[1]
ISO = ROOT / "build" / "MC8_HEX_OS.iso"
DATA = ROOT / "build" / "MC8_HEX_Data.img"
PROMPT = b"mc8> "
# Read one queued key (syscall 10) and return it as the exit code (syscall 2).
KEY_APP = "B80A000000CD8089C3B802000000CD80"


def find_qemu(explicit):
    if explicit:
        return shutil.which(explicit)
    for name in ("qemu-system-x86_64",):
        found = shutil.which(name)
        if found:
            return found
    if os.name == "nt":
        for name in ("qemu-system-x86_64.exe",):
            candidate = Path(os.environ.get("ProgramFiles", r"C:\Program Files")) / "qemu" / name
            if candidate.is_file():
                return str(candidate)
    return None


def prepare_disk(directory):
    """Only copy sector zero. Never put an existing snapshot in the test VM."""
    size = DATA.stat().st_size
    with DATA.open("rb") as src:
        header = src.read(512)
    if header[:12] not in (b"MC8-DATA-X7\0", b"MC8-DATA-X6\0", b"MC8-DATA-X5\0", b"MC8-DATA-X3\0", b"MC8-DATA-X4\0") or size < (132291 if header[10]==55 else 33075 if header[10]==54 else 4137 if header[10]==53 else 519) * 512 or size % 512:
        raise ValueError("Expected an MC-8 X3, X4, X5, X6 or X7 disk with room for both snapshot slots")
    with (directory / "test.img").open("xb") as disk:
        disk.write(header)
        disk.truncate(size)


def verify_saved_disk(directory):
    """Inspect the guest's first snapshot commit without translating binary files."""
    with (directory / "test.img").open("rb") as disk:
        kind=int(chr(disk.read(12)[10]))
        large=kind==5
        span=66145 if kind==7 else 16537 if kind==6 else 2068 if large else 259
        disk.seek(512)
        slot = disk.read(span * 512)
    if len(slot) != span * 512:
        raise RuntimeError("Temporary disk truncated after save")
    magic, generation, _, version = struct.unpack_from("<4I", slot)
    if (magic, generation, version & 255) != (0x4d433846, 1, max(4,kind)):
        raise RuntimeError("Missing first snapshot commit in disposable disk")
    files = {}
    for i in range(version>>8 if kind==7 else 1024 if kind==6 else 128 if large else 16):
        p = 16 + i * 8268
        used, length, raw = struct.unpack_from("<3I", slot, p + 64 + 8192)
        if used:
            name = slot[p:p+64].split(b"\0", 1)[0]
            files[name] = (raw, slot[p+64:p+64+length])
    for name, item in ((b"note", (0, b"test123")), (b"key.bin", (1, bytes.fromhex(KEY_APP))),
                       (b"crash.bin", (1, bytes.fromhex("0F0B")))):
        if files.get(name) != item:
            raise RuntimeError(f"snapshot lost type, length or bytes of {name!r}")


class Keyboard:
    """A private QMP connection. Only PS/2 key events go through this path."""
    def __init__(self, conn, stream):
        self.conn, self.stream = conn, stream
        self.request_id = 0
        if "QMP" not in self.receive():
            raise RuntimeError("Missing QMP greeting")
        self.execute("qmp_capabilities", {})

    def receive(self):
        line = self.stream.readline(65536)
        if not line:
            raise RuntimeError("QEMU closed the keyboard control channel")
        message = json.loads(line)
        if not isinstance(message, dict):
            raise RuntimeError("Malformed QMP response")
        return message

    def execute(self, name, arguments):
        self.request_id += 1
        request = {"execute": name, "arguments": arguments, "id": self.request_id}
        self.conn.sendall(json.dumps(request).encode("ascii") + b"\r\n")
        for _ in range(128):
            reply = self.receive()
            if "event" in reply:
                continue
            if reply.get("id") != self.request_id or "return" not in reply:
                raise RuntimeError(f"QMP {name} failed: {reply!r}")
            return
        raise RuntimeError(f"Too many asynchronous events waiting for QMP {name}")

    def type(self, *codes):
        for code in codes:
            events = [{"type": "key", "data": {"down": down,
                       "key": {"type": "qcode", "data": code}}} for down in (True, False)]
            self.execute("input-send-event", {"events": events})
            # QMP acknowledges event injection before the guest services IRQ1.
            time.sleep(0.08)


class Console:
    def __init__(self, proc, args, keyboard):
        self.proc = proc
        self.timeout = args.timeout
        self.delay = args.delay
        self.keyboard = keyboard
        self.queue = queue.Queue()
        self.thread = threading.Thread(target=self._read, daemon=True)
        self.thread.start()

    def _read(self):
        try:
            while True:
                chunk = self.proc.stdout.read(4096)
                if not chunk:
                    return
                self.queue.put(chunk)
        finally:
            self.queue.put(None)

    def expect(self, label, *expected):
        deadline = time.monotonic() + self.timeout
        transcript = bytearray()
        while not transcript.endswith(PROMPT):
            try:
                chunk = self.queue.get(timeout=max(0, deadline - time.monotonic()))
            except queue.Empty:
                raise RuntimeError(f"{label}: no MC-8 prompt after {self.timeout:g}s") from None
            if chunk is None:
                raise RuntimeError(f"{label}: QEMU exited before the next prompt")
            transcript.extend(chunk)
            sys.stdout.write(chunk.decode("ascii", "replace").replace("\r", ""))
            sys.stdout.flush()
            if len(transcript) > 1024 * 1024:
                raise RuntimeError(f"{label}: unexpectedly long guest response")
            if b"HALTED" in transcript:
                raise RuntimeError(f"{label}: guest halted")
        reply = transcript[:-len(PROMPT)].decode("ascii", "replace")
        failures = [line for line in reply.splitlines() if line.lstrip().startswith("FAIL ")]
        if failures:
            raise RuntimeError(f"{label} reported {failures!r}")
        for text in expected:
            if text.upper() not in reply.upper():
                raise RuntimeError(f"{label} did not report {text!r}")
        return reply

    def check(self, command, *expected):
        for byte in (command + "\r").encode("ascii"):
            self.proc.stdin.write(bytes([byte]))
            if self.delay:
                time.sleep(self.delay)
        return self.expect(command, *expected)


def connect(listener, proc, timeout):
    listener.settimeout(0.2)
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if proc.poll() is not None:
            raise RuntimeError(f"QEMU exited during startup (status {proc.returncode})")
        try:
            conn, _ = listener.accept()
            conn.settimeout(timeout)
            return conn
        except socket.timeout:
            continue
    raise RuntimeError("QEMU did not open the QMP keyboard control channel")


@contextmanager
def boot(args, directory):
    # QEMU connects to our already-bound loopback port. It never listens on a
    # public monitor socket, and there is no race to claim a guessed free port.
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        cmd = [
            str(args.qemu), "-machine", "pc", "-accel", "tcg", "-m", str(args.ram),
            "-vga", args.vga, "-display", "none", "-nic", "none", "-no-reboot",
            "-monitor", "none", "-qmp", f"tcp:127.0.0.1:{listener.getsockname()[1]}",
            "-serial", "stdio", "-boot", "order=d", "-cdrom", "test.iso",
            "-drive", "file=test.img,format=raw,if=ide,index=0",
        ]
        if args.uefi_code:
            cmd += ["-drive","if=pflash,format=raw,readonly=on,file=code.fd",
                    "-drive","if=pflash,format=raw,file=vars.fd"]
        with subprocess.Popen(cmd, cwd=directory, stdin=subprocess.PIPE,
                              stdout=subprocess.PIPE, bufsize=0) as proc:
            guest = None
            try:
                with connect(listener, proc, args.timeout) as conn, conn.makefile("rb") as stream:
                    listener.close()
                    guest = Console(proc, args, Keyboard(conn, stream))
                    guest.expect("boot", "MC-8 HEX OS", "X86-64 LONG MODE / "+("UEFI" if args.uefi_code else "BIOS"))
                    yield guest
            finally:
                if proc.poll() is None:
                    proc.terminate()
                    try:
                        proc.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        proc.kill()
                        proc.wait()
                if guest:
                    guest.thread.join(timeout=2)


def check_resident(guest):
    result = guest.check("run apps/loop.elf", "RESIDENT PID:")
    match = re.search(r"RESIDENT PID: ([1-9][0-9]*)\b", result)
    if not match:
        raise RuntimeError("Expected a positive resident PID")
    pid = match.group(1)
    for _ in range(10):
        time.sleep(0.1)
        status = guest.check("ps", f"PID: {pid} SLICES:")
        if re.search(rf"PID: {pid} SLICES: [1-9][0-9]*\b", status):
            break
    else:
        raise RuntimeError(f"Resident PID {pid} never acquired a timer slice")
    guest.check("stop", "ALL RESIDENTS STOPPED")
    guest.check("ps", "NO RESIDENT JOBS")


def check_app_key(guest):
    # F9 routes one key to the app queue. A subsequent PS/2 command also
    # synchronizes the guest with the make/break events before serial exec.
    guest.keyboard.type("f9", "a", "i", "n", "f", "o", "ret")
    guest.expect("PS/2 info", "MC-8 HEX OS")
    guest.check("exec key.bin", "EXEC EXIT: 97")


def number(text,key):
    match=re.search(re.escape(key)+r" *([0-9]+)",text)
    if not match:
        raise RuntimeError(f"Missing counter {key}")
    return int(match.group(1))


def window_test(guest):
    start=number(guest.check("mem"),"ALLOCATED PAGES:")
    guest.check("win list","WINDOWS   3")
    guest.check("win run apps/pulse.elf","RESIDENT PID:")
    guest.check("win move 4 55 130")
    guest.check("win resize 4 440 275")
    guest.check("win min 4")
    guest.check("win list","MINIMIZED")
    first=number(guest.check("ps","WINDOW: 4"),"OUTPUT:")
    for _ in range(16):
        time.sleep(.2)
        if number(guest.check("ps","WINDOW: 4"),"OUTPUT:")>first:
            break
    else:
        raise RuntimeError("Minimized native app produced no further output")
    guest.check("win focus 4")
    guest.check("win max 4")
    guest.check("win close 4")
    guest.check("ps","NO RESIDENT JOBS")
    if number(guest.check("mem"),"ALLOCATED PAGES:")!=start:
        raise RuntimeError("Closing a native window did not reclaim its pages")


def guest_soak(guest,seconds):
    start=time.monotonic()
    baseline=number(guest.check("mem"),"ALLOCATED PAGES:")
    cycle=0
    prev=number(guest.check("ticks"),"TIMER TICKS:")
    while time.monotonic()-start<seconds:
        cycle+=1
        check_resident(guest)
        window_test(guest)
        guest.check("app memory","APP EXIT OK")
        guest.check("studio gen 4x4 3 soak","HEX STUDIO")
        guest.check("ai quick","FAIL 0")
        guest.check("elf apps/long.elf","ELF EXIT: 64")
        guest.check("exec crash.bin","EXEC FAULT")
        guest.check("cat note","test123")
        if cycle%10==1:
            guest.check("ai test","FAIL 0","PASS BATCH X87 ISOLATION","PASS ELF64")
            guest.check("save","SAVED TO MC8 DISK")
        if number(guest.check("mem"),"ALLOCATED PAGES:")!=baseline:
            raise RuntimeError(f"Page imbalance after cycle {cycle}")
        tick=number(guest.check("ticks"),"TIMER TICKS:")
        if tick<=prev:
            raise RuntimeError("PIT heartbeat stopped")
        prev=tick
        print(f"\nCycle {cycle} at {time.monotonic()-start:.1f}s, pages {baseline}, ticks {tick}")
    print(f"PASS {cycle} guest soak cycles in {time.monotonic()-start:.1f}s")


def exercise(args):
    with tempfile.TemporaryDirectory(prefix="mc8-smoke-") as name:
        folder = Path(name)
        shutil.copyfile(ISO, folder / "test.iso")
        prepare_disk(folder)
        if args.uefi_code:
            shutil.copyfile(args.uefi_code,folder/"code.fd")
            shutil.copyfile(args.uefi_vars,folder/"vars.fd")
        print("Booting MC-8 HEX OS with a temporary data disk.", flush=True)
        with boot(args, folder) as guest:
            guest.keyboard.type("i", "n", "f", "o", "ret")
            guest.expect("PS/2 info", "MC-8 HEX OS")
            guest.check("services","DISPLAY: "+("SERIAL ONLY" if args.vga=="none" else "READY"),
                        "FIRMWARE: "+("UEFI" if args.uefi_code else "BIOS"))
            guest.check("suite studio","Hex Studio Pro X")
            guest.check("step","Tick")
            guest.check("suite lab","Hex Lab X")
            guest.check("exit")
            guest.check("suite terminal","Hex Terminal Pro X")
            guest.check("exit")
            guest.check("suite nexus","HEX Nexus X")
            guest.check("run","Average: 5.5")
            guest.check("exit")
            guest.check("suite omniverse","Omniverse X")
            guest.check("step")
            guest.check("exit")
            guest.check("suite lite","HEX OS Lite")
            guest.check("calc 7*(3+2)","35")
            guest.check("ai quick", "PASS VXI8", "PASS M14", "PASS HEX STUDIO", "PASS PROCEDURES")
            guest.check("app monitor", "APP EXIT OK")
            guest.check("studio last", "MONITOR")
            guest.check("ai test", "PASS FIVE RING3 DESKTOP REPORTS", "PASS PREEMPTION",
                        "PASS RING3 APP SYSCALLS", "PASS RESIDENT X87 AND YIELD",
                        "PASS ELF64 LONG MODE EXIT 64", "PASS BATCH X87 ISOLATION", "PASS M14 SYSCALL", "FAIL 0")
            guest.check("!appmem check","APP MAPS OK")
            guest.check("!appmem test","APP ISOLATION PASS 60 DENIALS")
            guest.check("!appmem test","APP ISOLATION PASS 60 DENIALS")
            guest.check("!appmem trim","denied 120  quarantine 0")
            guest.check("!appmem check","APP MAPS OK")
            guest.check("soak start 1","SOAK RUNNING","SAMPLES 1")
            guest.check("soak stop","SOAK STOPPED")
            guest.check("soak save short.log","SOAK REPORT IN RAM")
            guest.check("cat short.log","SOAK STOPPED")
            guest.check("sendkey Z", "QUEUED APP KEYS: 1")
            guest.check("vmprobe", "STATIC CHECKS: 8/8", "PASS RESIDENT X87 AND YIELD")
            guest.check("installdemo", "DEMO INSTALLED", "RESIDENT DEMO INSTALLED")
            guest.check("elf apps/demo.elf", "ELF EXIT: 21")
            guest.check("elf apps/long.elf", "ELF EXIT: 64")
            check_resident(guest)
            window_test(guest)
            guest.check("import key.bin " + KEY_APP, "RAW  16 BYTES")
            guest.check("exec key.bin", "EXEC EXIT: 90")  # vmprobe preserved Z
            check_app_key(guest)
            guest.check("import crash.bin 0F0B", "RAW  2 BYTES")
            guest.check("exec crash.bin", "EXEC FAULT")
            guest.check("fault", "LAST APP FAULT", "VECTOR 00000006", "RIP    0000000040000000")
            guest.check("touch note", "CREATED")
            guest.check("write note test123", "WRITTEN")
            status = guest.check("serial", "COM1 115200 8N1", "RX DROPS 0", "ERRORS 0")
            if not re.search(r"IRQ4 [1-9][0-9]*\b", status):
                raise RuntimeError("Expected COM1 to have received IRQ4 interrupts")
            guest.check("save", "SAVED TO MC8 DISK")
        verify_saved_disk(folder)
        print("\nRebooting from the ISO with the same temporary disk.", flush=True)
        with boot(args, folder) as guest:
            guest.check("cat note", "test123")
            guest.check("size key.bin", "RAW  16 BYTES")
            check_app_key(guest)
            guest.check("elf apps/demo.elf", "ELF EXIT: 21")
            if args.soak_seconds:
                guest_soak(guest,args.soak_seconds)
        if args.soak_seconds:
            with boot(args,folder) as guest:
                guest.check("cat note","test123")
                guest.check("elf apps/long.elf","ELF EXIT: 64")
                guest.check("size key.bin","RAW  16 BYTES")
        print("\nPASS QEMU two-boot test: IRQ4, PS/2, ring 3, x87, preemption, "
              "UD2 recovery, VM probe and raw/text disk persistence")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", default=os.environ.get("QEMU"),
                        help="path to qemu-system-x86_64")
    parser.add_argument("--if-available", action="store_true",
                        help="skip only if no QEMU executable is found")
    parser.add_argument("--timeout", type=float, default=120,
                        help="seconds to wait per guest prompt or QMP response (default 120)")
    parser.add_argument("--delay", type=float, default=0.035,
                        help="seconds between serial input bytes (default 0.035)")
    parser.add_argument("--ram",type=int,default=512,choices=[512,768,1024])
    parser.add_argument("--vga",choices=["std","virtio","none"],default="std")
    parser.add_argument("--uefi-code",type=Path,help="OVMF_CODE firmware file")
    parser.add_argument("--uefi-vars",type=Path,help="matching pristine OVMF_VARS file")
    parser.add_argument("--soak-seconds",type=int,default=0,help="run repeated workloads in guest two, then boot a third time")
    args = parser.parse_args()
    if args.soak_seconds<0 or bool(args.uefi_code)!=bool(args.uefi_vars):
        parser.error("Use a nonnegative duration and provide both OVMF files for UEFI")
    if not (0 < args.timeout <= 3600 and 0 <= args.delay <= 10):
        parser.error("Choose a timeout of up to 3600 seconds and a delay from 0 to 10 seconds")
    emulator = find_qemu(args.qemu)
    if not emulator:
        if args.if_available:
            print("SKIP QEMU smoke test: x86 system emulator not found. No guest boot was tested.")
            return 0
        parser.error("QEMU unavailable. Install an x86 system emulator or provide --qemu PATH")
    args.qemu = Path(emulator).resolve()
    if not ISO.is_file() or not DATA.is_file():
        parser.error("Extract both build files or run sh build.sh and python3 disk.py")
    try:
        exercise(args)
    except (OSError, RuntimeError, ValueError) as exc:
        print(f"\nQEMU smoke test failed. {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
