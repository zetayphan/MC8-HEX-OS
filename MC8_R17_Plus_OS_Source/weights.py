"""Pack the supplied VXi8 checkpoint into the little-endian layout in vxi.c."""
import json
import math
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
CONFIG = dict(vocab_size=256, dim=64, layers=2, heads=4, ff_dim=256, max_seq_len=160)


def fields():
    yield "embed.weight", 256, 64
    yield "pos.weight", 160, 64
    for layer in range(2):
        for name, rows, cols in [
            ("ln1", 64, 0), ("qkv", 192, 64), ("proj", 64, 64),
            ("ln2", 64, 0), ("ff.0", 256, 64), ("ff.2", 64, 256),
        ]:
            yield f"blocks.{layer}.{name}.weight", rows, cols
            yield f"blocks.{layer}.{name}.bias", rows, 0
    yield "norm.weight", 64, 0
    yield "norm.bias", 64, 0


def pack(path, *, full=False):
    """The kernel consumes IEEE binary16. Tests can also emit binary32."""
    dtype, size = ("f", 4) if full else ("e", 2)
    data = json.loads(path.read_text(encoding="utf-8"))
    if data["format"] != "mc8-v30-browser-f32-v1" or data["trained"] is not True:
        raise ValueError("Expected a trained MC-8 browser f32 checkpoint")
    if any(data["config"].get(k) != v for k, v in CONFIG.items()):
        raise ValueError("VXi8 checkpoint dimensions differ from vxi.c")
    tensors = data["weights"]
    binary = bytearray()
    for name, rows, cols in fields():
        tensor = tensors.pop(name)
        if len(tensor) != rows:
            raise ValueError(f"Wrong number of rows in {name}")
        for row in (tensor if cols else [tensor]):
            if len(row) != (cols or rows) or not all(math.isfinite(v) for v in row):
                raise ValueError(f"Invalid row in {name}")
            try:
                binary.extend(struct.pack(f"<{len(row)}{dtype}", *row))
            except OverflowError as error:
                raise ValueError(f"Parameter outside packed range in {name}") from error
    if tensors or len(binary) != 126720 * size:
        raise ValueError("VXi8 tensor layout mismatch")
    return binary


if __name__ == "__main__":
    blob = pack(ROOT / "reference/ai/weights.json")
    (ROOT / "build").mkdir(exist_ok=True)
    (ROOT / "build/weights.bin").write_bytes(blob)
    print(f"VXi8: {len(blob) // 2:,} binary16 parameters ({len(blob):,} bytes)")
