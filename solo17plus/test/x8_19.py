"""Verify the R19 host disk protocol using disposable guest profiles.

Run after build.py with Python 3.10+. To include migration, supply test
executables built with each release's test/host.py in the order R17-Plus R17 R18.
All disk damage is confined to files generated in a temporary directory.
"""
from pathlib import Path
from tempfile import TemporaryDirectory
from hashlib import sha256
from struct import unpack_from
import os
import subprocess
import sys
import zlib
from host import compile_host

MIB = 1024 * 1024
BLOCK = 256 * 1024
DISK = 'MC8_HEX_Data.img'


def click(x, y):
    return f':m {x} {y} 1\n:m {x} {y} 0\n'


def digest(path):
    h = sha256()
    with path.open('rb') as f:
        while chunk := f.read(MIB):
            h.update(chunk)
    return h.digest()


def decode(path, offset=0, reference=None):
    """Independently parse an ordinary profile's full or incremental image."""
    with path.open('rb') as f:
        f.seek(offset)
        header = f.read(512)
        tag, gen, size, stored, parent, vault = unpack_from('<6I', header)
        assert tag == 0x3831584d and gen and not vault
        assert 512 <= size <= 264577 * 512 and not size % 512
        assert 516 <= stored <= 264577 * 512 + 4 * MIB
        assert parent == (reference[0] if reference else 0)
        body = bytearray()
        inherited = compressed = 0
        for i in range(0, size, BLOCK):
            n = unpack_from('<I', f.read(4))[0]
            length = min(size - i, BLOCK)
            assert n <= BLOCK + 4096
            if not n:
                data = reference[1][i:i + length]
                inherited += 1
            else:
                raw = f.read(n)
                assert raw[0] in (0, 1) and len(raw) == n
                data = zlib.decompress(raw[1:], -15) if raw[0] else raw[1:]
                compressed += raw[0]
            assert len(data) == length
            body.extend(data)
        assert f.tell() == offset + stored
        if not offset:
            assert not f.read(1)
    assert len(body) == size and sha256(body).digest() == header[24:56]
    magic, g, _, flags = unpack_from('<4I', body)
    assert magic == 0x4d433846 and g == gen and flags & 255 == 7
    assert (flags >> 8) <= 16384
    assert size == ((16 + (flags >> 8) * 8268 + 511) // 512) * 512
    return gen, body, inherited, compressed


def tests(root, current, older):
    def run(profile, script, program=current, **extra):
        env = dict(os.environ, LOCALAPPDATA=str(root / profile))
        env.update(extra)
        result = subprocess.run([program], cwd=root, env=env, input=script,
                                timeout=180, text=True, capture_output=True)
        assert result.returncode == 0, (result.returncode, result.stdout[-900:], result.stderr[-600:])
        return result.stdout

    def directory(profile, release=19):
        return root / profile / ('MC8-R17-Plus' if release==19 else f'MC8-R{release}-Solo')

    for i, old in enumerate(older):
        version = 17 + i
        profile = f'migration{version}'
        src = directory(profile, version) / DISK
        dst = directory(profile) / DISK
        first = f'R{version} first draft'
        second = f'R{version} revised'
        out = run(profile, f':g n\nlegacy.txt\n:t {first}\n:g s\n:c a\n:t {second}\n:g s\n', old)
        assert out.count('SAVED TO MC8 DISK') == 2 and not dst.exists(), out
        assert src.stat().st_size == 72 * MIB
        before = digest(src)
        run(profile, '', MC8_TEST_IMPORT='C')
        assert not dst.exists() and digest(src) == before
        out = run(profile, '!cat legacy.txt\n!diskstat\n', MC8_TEST_IMPORT='Y')
        assert second in out and 'SAVED GENERATION: 2' in out, out
        assert dst.stat().st_size == 256 * MIB
        with dst.open('rb') as f:
            assert f.read(14) == b'MC8-DATA-X8\0\x01\0'
        with src.open('rb') as f:
            for slot in range(2):
                gen, body, _, _ = decode(dst, 512 + slot * 128 * MIB)
                f.seek((1 + slot * 66145) * 512)
                assert gen == slot + 1 and body == f.read(len(body))
        out = run(profile, '!touch new.txt\n!write new.txt independent R19 data\n!save\n')
        assert 'SAVED TO MC8 DISK' in out
        out = run(profile, '!cat legacy.txt\n!cat new.txt\n!diskstat\n')
        assert second in out and 'independent R19 data' in out and 'SAVED GENERATION: 3' in out, out
        out = run(profile, '!cat legacy.txt\n!ls\n!diskstat\n', old)
        assert second in out and 'new.txt' not in out and digest(src) == before, out
        print(f'PASS R{version} to R17 Plus import cancel and consent. Two X7 slots migrated byte-for-byte, both cold restarts, source unchanged.')

    profile = 'timeline'
    base = directory(profile)
    disk = base / DISK
    payload = bytes(range(256)) * 3100
    source = root / 'sample.bin'
    source.write_bytes(payload)
    sequence = '!touch version.txt\n:k2\n' + click(800, 207) + ':g h\n'
    sequence += ''.join(f'!write version.txt generation {i:02}\n!save\n' for i in range(1, 23))
    out = run(profile, sequence, MC8_OPEN17=str(source))
    assert out.count('SAVED TO MC8 DISK') == 22 and 'SNAPSHOT FAILED' not in out, out[-1600:]
    points = sorted(base.glob('MC8_Auto_*.x8'))
    assert len(points) == 20
    total_reused = 0
    for g in range(3, 23):
        p = points[(g - 1) % 20]
        bg = g - (g - 1) % 5
        reference = decode(base / f'MC8_Base_{((bg-1)//5)%5+1:02}.x8') if g != bg else None
        gen, data, reused, compressed = decode(p, reference=reference)
        assert gen == g and f'generation {g:02}'.encode() in data
        assert compressed and len(data) > len(payload) and p.stat().st_size < len(data)
        if reference:
            assert reused >= 2
        total_reused += reused
    assert decode(disk, 512 + 128 * MIB)[:2] == (gen, data)
    assert decode(disk, 512)[0] == 21
    print(f'PASS 22 commits, 20 rotating points, independent raw DEFLATE and digest checks, {total_reused} inherited blocks.')

    before = digest(disk)
    cancel = ':k12\n' + click(891, 415) + click(905, 415)
    run(profile, cancel)
    assert digest(disk) == before and not list(base.glob('MC8_PreRestore*'))
    oldest = ':k12\n' + click(758, 207) * 6 + click(895, 415) + click(780, 415)
    out = run(profile, oldest)
    assert 'RECOVERY COMPLETE' in out, out
    backups = list(base.glob('MC8_PreRestore_*.img'))
    assert len(backups) == 1 and digest(backups[0]) == before and digest(disk) != before
    out = run(profile, '!cat version.txt\n!diskstat\n')
    assert 'generation 03' in out and 'SAVED GENERATION: 23' in out, out
    assert decode(disk, 512)[0] == 23
    print('PASS restore cancellation, recovery of oldest delta on page 7, byte-exact safety backup and restart.')

    with disk.open('r+b') as f:
        f.seek(512 + 24)
        byte = f.read(1)[0]
        f.seek(-1, 1)
        f.write(bytes([byte ^ 1]))
    corrupt = digest(disk)
    out = run(profile, '!cat version.txt\n!diskstat\n')
    assert 'SAVED GENERATION: 22' in out and 'generation 22' in out and digest(disk) == corrupt, out
    print('PASS bad latest slot rejected, previous verified X8 generation selected, damaged image preserved.')

    compare = ':k12\n' + click(765, 415) + click(898, 273)
    out = run('compare', '!touch one.txt\n!write one.txt old\n!save\n!write one.txt new\n!save\n:g h\n' + compare +
              ':g s\n!cat one.txt\n!cat recovered/0001-one.txt\n')
    assert '\nnew\n' in out and '\nold\n' in out, out
    out = run('compare', '!cat one.txt\n!cat recovered/0001-one.txt\n')
    assert '\nnew\n' in out and '\nold\n' in out and not list(directory('compare').glob('MC8_PreRestore*')), out
    print('PASS F12 Compare saved an individual old revision under recovered/ while keeping the current text.')


if __name__ == '__main__':
    with TemporaryDirectory() as tmp:
        hosts = [Path(p).resolve() for p in sys.argv[1:]]
        if not hosts:
            hosts.append(Path(tmp) / 'guest')
            compile_host(hosts[0])
        tests(Path(tmp), hosts[0], hosts[1:])
