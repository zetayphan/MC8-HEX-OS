"""Restore only the five pinned external inputs from a local R17 Plus or R17 Solo source ZIP."""
from pathlib import Path
import argparse
from hashlib import sha256
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parent
# local path, archive path inside the previous release, length, SHA-256
INPUTS = (
    ('mp314/libmpg123.so.0.48.3', 'solo17/guest/mp314/libmpg123.so.0.48.3', 381112, 'b5963c5d72f19d4c86010150277a9630a13ce784b4f8af27659b66b69b25b3b8'),
    ('transport/libmbedcrypto.so.3.6.6', 'solo17/transport/libmbedcrypto.so.3.6.6', 624880, 'd0fa156bfb6e7cd2d0ea0f8c164dfe50815b128fc4def6c44aa8a2f5d6ec85ef'),
    ('transport/libmbedtls.so.3.6.6', 'solo17/transport/libmbedtls.so.3.6.6', 317352, 'd9c486b150545d7075a95042ceb0f98512b72d6173b024c7069862471440db07'),
    ('transport/libmbedx509.so.3.6.6', 'solo17/transport/libmbedx509.so.3.6.6', 87976, '778ed5e361588b9f1200964bf62187d745ee041b82628d91d583ba1e5c3ffbbd'),
    ('transport/roots.derlist', 'solo17/transport/roots.derlist', 158511, '61e24f2c5eaa2ce2a5aa0378f0261719c0ee125b08a09976e84efe1502083d03'),
)


def prepare(archive):
    pending = []
    with ZipFile(archive) as z:
        for name, member, size, digest in INPUTS:
            if member not in z.namelist():
                member = member.replace('solo17/', 'solo17plus/', 1)
            dest = ROOT / name
            if dest.parent.is_symlink() or dest.is_symlink():
                raise SystemExit(f"Refusing symbolic link at {name}")
            if dest.exists():
                if dest.is_file() and dest.stat().st_size == size and sha256(dest.read_bytes()).hexdigest() == digest:
                    continue
                raise SystemExit(f"Existing input differs at {name}. No files replaced.")
            if member not in z.namelist() or z.getinfo(member).file_size != size:
                raise SystemExit(f"Missing or incompatible input {member}")
            data = z.read(member)
            if sha256(data).hexdigest() != digest:
                raise SystemExit(f"Checksum mismatch for {member}")
            pending.append((dest, data))
    for dest, data in pending:
        with dest.open("xb") as stream:
            stream.write(data)
    print(f"Verified five R17 inputs and restored {len(pending)}.")


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path, help="Path to MC8_R17_Plus_Solo_Source.zip or MC8_R17_Solo_Source.zip")
    prepare(cli.parse_args().archive)
