#!/usr/bin/env python3
"""Create, inspect or extract a powered-off MC-8 X7 disk. Never updates a disk."""
import argparse
import os
from pathlib import Path
import re
import stat
import struct
import sys

VOLUME = b"MC8-DATA-X7\0"
SIZE = 72 * 1024 * 1024
SECTOR, SPAN, FILES, NAME, LIMIT = 512, 66145 * 512, 4096, 64, 8192
STRIDE = NAME + LIMIT + 12
MAGIC, VERSION = 0x4D433846, 7
HEADER = struct.Struct("<4I")
META = struct.Struct("<3I")
RAW = {".bin", ".raw", ".elf", ".png", ".jpg", ".jpeg", ".webp", ".gif", ".art", ".bmp", ".img"}


def require(valid, reason):
    if not valid:
        raise ValueError(reason)


def checksum(slot):
    """FNV-1a over the full slot, skipping the four stored checksum bytes."""
    value = 2166136261
    for region in (memoryview(slot)[:8], memoryview(slot)[12:]):
        for byte in region:
            value = ((value ^ byte) * 16777619) & 0xffffffff
    return value


def check_name(name):
    require(0 < len(name) < NAME and re.fullmatch(r"[a-z0-9._-]+(?:/[a-z0-9._-]+)*", name),
            f"Invalid MC-8 path {name!r}")
    for part in name.split("/"):
        require(part not in {".", ".."}, f"Unsafe path {name!r}")
        if os.name == "nt":
            require(not part.endswith(".") and not re.fullmatch(
                r"(?:con|aux|nul|prn|com[0-9]|lpt[0-9])(?:\..*)?", part), f"Unsafe Windows path {name!r}")


def path_without_links(path):
    """Reject symlinks or junctions in the existing part of a supplied path."""
    path = Path(path).expanduser()
    require(".." not in path.parts, "Use a path without .. components")
    path = path.absolute()
    for parent in (*reversed(path.parents), path):
        try:
            info = parent.lstat()
        except FileNotFoundError:
            break
        require(not stat.S_ISLNK(info.st_mode) and
                not (getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT),
                f"Refusing symbolic link or junction {parent}")
    return path


def read_regular(path, max_size):
    require(stat.S_ISREG(path.lstat().st_mode), f"Expected a regular file {path}")
    flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_BINARY", 0)
    with os.fdopen(os.open(path, flags), "rb") as stream:
        props = os.fstat(stream.fileno())
        require(stat.S_ISREG(props.st_mode) and props.st_size <= max_size, f"Invalid type or size for {path}")
        data = stream.read(max_size + 1)
        require(len(data) == props.st_size, f"File changed while reading {path}")
        return data


def collect(root, binary, text, split=False):
    root = path_without_links(root)
    require(root.is_dir(), f"Expected an input directory {root}")
    require(not binary & text, "A suffix cannot be both text and binary")
    files = {}
    todo = [root]
    while todo:
        for path in todo.pop().iterdir():
            path = path_without_links(path)
            name = path.relative_to(root).as_posix()
            check_name(name)
            if path.is_dir():
                todo.append(path)
                continue
            require(len(files) < FILES, "More than 4096 records")
            data = read_regular(path, 1000*LIMIT if split else LIMIT)
            require(name not in files, f"Record collision for {name}")
            if len(data)>LIMIT:
                for i in range(0,len(data),LIMIT):
                    key=name if not i else name+f".{i//LIMIT:03d}"
                    check_name(key)
                    require(key not in files and len(files)<FILES, f"Collision or disk full for {key}")
                    files[key]=(data[i:i+LIMIT],True)
                continue
            plain = len(data) < LIMIT and all(b in (9, 10, 13) or 32 <= b <= 126 for b in data)
            raw = name==".hx12.key" or not plain or path.suffix in RAW | binary or name.startswith("omni/")
            if path.suffix in text:
                require(len(data) < LIMIT and b"\0" not in data, f"Invalid text file {name}")
                raw = False
            files[name] = (data, raw)
    return files


def create(image, directory=None, binary=(), text=(), split=False):
    path = path_without_links(image)
    files = collect(directory, set(binary), set(text), split) if directory is not None else {}
    slot = bytearray(((16+STRIDE*len(files)+511)//512)*512)
    HEADER.pack_into(slot, 0, MAGIC, 1, 0, VERSION|(len(files)<<8))
    for i, (name, (data, raw)) in enumerate(sorted(files.items())):
        off = HEADER.size + STRIDE * i
        slot[off:off+len(name)] = name.encode("ascii")
        slot[off+NAME:off+NAME+len(data)] = data
        META.pack_into(slot, off+NAME+LIMIT, 1, len(data), int(raw))
    struct.pack_into("<I", slot, 8, checksum(slot))
    # The first generation is in A. The guest's next save commits to B.
    with path.open("xb") as stream:
        stream.write(VOLUME)
        stream.seek(SECTOR)
        stream.write(slot)
        stream.truncate(SIZE)
    return len(files)


def records(slot,count=FILES):
    files = {}
    for i in range(count):
        off = HEADER.size + i * STRIDE
        namebuf = slot[off:off+NAME]
        used, size, raw = META.unpack_from(slot, off+NAME+LIMIT)
        require(used <= 1 and not namebuf[-1], f"Bad record {i}")
        if not used:
            continue
        name = namebuf.split(b"\0", 1)[0].decode("ascii")
        check_name(name)
        require(name not in files and size <= LIMIT and raw <= 1, f"Bad metadata in record {i}")
        data = slot[off+NAME:off+NAME+LIMIT]
        require(raw or (size < LIMIT and data.find(b"\0") == size), f"Bad text length in {name}")
        files[name] = data[:size], bool(raw)
    return files


def inspect(image, verbose=True):
    disk = read_regular(path_without_links(image), SIZE)
    legacy=len(disk)==4194304 and disk.startswith(b"MC8-DATA-X5\0")
    six=len(disk)==20971520 and disk.startswith(b"MC8-DATA-X6\0")
    span,version_id,count=(2068*512,5,128) if legacy else (16537*512,6,1024) if six else (SPAN,VERSION,FILES)
    require(legacy or six or (len(disk) == SIZE and disk.startswith(VOLUME)), "Expected an X5, X6 or X7 data disk")
    valid, empty = [], 0
    for index, label in enumerate("AB"):
        start = SECTOR + index * span
        slot = disk[start:start+span]
        magic, gen, stored, version = HEADER.unpack_from(slot)
        if version_id==7:
            count,version=version>>8,version&255
            slot=slot[:((16+count*STRIDE+511)//512)*512]
        computed = checksum(slot) if magic else 0
        summary = (f"Slot {label}  version {version}  generation {gen}  "
                   f"stored {stored:08x}  computed {computed:08x}")
        if not any(slot):
            empty += 1
            result = "empty"
        else:
            try:
                require(magic == MAGIC and gen != 0, "bad slot header")
                require(count<=FILES and version == version_id, "unexpected slot version")
                require(stored == computed, "checksum mismatch")
                files = records(slot,count)
                valid.append((gen, label, files))
                result = f"valid  {len(files)} files"
            except ValueError as exc:
                result = f"invalid  {exc}"
        if verbose:
            print(summary, result)
    if not valid and empty == 2:
        if verbose:
            print("Blank disk with no committed snapshot")
        return None
    require(valid, "No valid disk generation")
    # Like diskload() in storage.c, retain A on equal generations.
    gen, label, files = max(valid, key=lambda row: row[0])
    if verbose:
        print(f"Selected {label}  generation {gen}")
        for name, (data, raw) in sorted(files.items()):
            print(f"{'raw' if raw else 'text':4}  {len(data):4d}  {name}")
    return gen, label, files


def extract(image, dest, verbose=True, join=False):
    selected = inspect(image, verbose)
    require(selected is not None, "Nothing to extract")
    files = selected[2]
    if join:
        files=dict(files)
        for name in sorted(files):
            if name not in files or len(files[name][0])!=LIMIT:continue
            parts=[files[name][0]]
            while len(parts[-1])==LIMIT and len(parts)<1000:
                key=f"{name}.{len(parts):03d}"
                if key not in files:break
                parts.append(files.pop(key)[0])
            files[name]=(b"".join(parts),True)
    for name in files:
        parts = name.split("/")
        require(not any("/".join(parts[:k]) in files for k in range(1, len(parts))),
                f"File and directory conflict for {name}")
    output = path_without_links(dest)
    output.mkdir(mode=0o700, exist_ok=False)
    for name, (data, _) in sorted(files.items()):
        path = output
        parts = name.split("/")
        for part in parts[:-1]:
            path = path / part
            path.mkdir(mode=0o700, exist_ok=True)
            path_without_links(path)
        with (path / parts[-1]).open("xb") as stream:
            stream.write(data)
    return len(files)


def suffix(text):
    if not re.fullmatch(r"\.[a-z0-9_-]+", text):
        raise argparse.ArgumentTypeError("Use a lowercase suffix such as .bin")
    return text


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    for op in ("create", "inspect", "extract"):
        p = sub.add_parser(op)
        p.add_argument("disk", type=Path)
        if op == "create":
            p.add_argument("--split",action="store_true",help="split large files into numbered kernel records")
            p.add_argument("source", nargs="?", type=Path)
            p.add_argument("--binary", action="append", type=suffix, default=[], metavar="SUFFIX")
            p.add_argument("--text", action="append", type=suffix, default=[], metavar="SUFFIX")
        elif op == "extract":
            p.add_argument("--join",action="store_true",help="join adjacent numbered kernel records")
            p.add_argument("destination", type=Path)
    args = parser.parse_args()
    try:
        if args.action == "create":
            n = create(args.disk, args.source, args.binary, args.text, args.split)
            print(f"Created {args.disk}  {n} files")
        elif args.action == "extract":
            n = extract(args.disk, args.destination, join=args.join)
            print(f"Extracted {n} files into {args.destination}")
        else:
            inspect(args.disk)
    except (OSError, ValueError) as exc:
        parser.exit(1, f"data_disk.py  {exc}\n")


if __name__ == "__main__":
    main()
