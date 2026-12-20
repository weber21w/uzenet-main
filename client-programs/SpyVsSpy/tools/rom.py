"""Strict iNES/NROM reader shared by the reproducible analysis tools."""
from dataclasses import dataclass
from hashlib import sha256
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def source_rom():
    candidates = sorted((ROOT / "assets").glob("*.nes"))
    if not candidates:
        candidates = sorted((ROOT / "resources").glob("*.nes"))
    if len(candidates) != 1:
        raise ValueError("Expected one .nes in assets/ (or legacy resources/); pass --rom")
    return candidates[0]


@dataclass
class Rom:
    raw: bytes
    header: bytes
    prg: bytes
    chr: bytes
    mirroring: str

    @classmethod
    def read(cls, path):
        raw = Path(path).read_bytes()
        if len(raw) < 16 or raw[:4] != b"NES\x1a":
            raise ValueError("Missing iNES header")
        h = raw[:16]
        if h[7] & 0x0c:
            raise ValueError("Only standard iNES is supported")
        mapper = (h[6] >> 4) | (h[7] & 0xf0)
        if mapper or h[4:6] != bytes((2, 1)) or h[6] & 0x0e:
            raise ValueError("Expected trainer-free, non-battery NROM-256 with 8 KiB CHR ROM")
        if len(raw) != 16 + 32768 + 8192:
            raise ValueError("Unexpected ROM length or trailing data")
        return cls(raw, h, raw[16:32784], raw[32784:],
                   "vertical" if h[6] & 1 else "horizontal")

    @property
    def digest(self):
        return sha256(self.raw).hexdigest()

    @property
    def vectors(self):
        return {name: int.from_bytes(self.prg[32762 + i * 2:32764 + i * 2], "little")
                for i, name in enumerate(("nmi", "reset", "irq"))}


def chr_pixels(chr_data):
    """512 tiles, each 64 row-major color indices, without palette guesses."""
    return [bytes(((chr_data[t + y] >> (7 - x)) & 1) |
                  (((chr_data[t + y + 8] >> (7 - x)) & 1) << 1)
                  for y in range(8) for x in range(8))
            for t in range(0, len(chr_data), 16)]


def write_if_changed(path, value):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    value = value.encode() if isinstance(value, str) else value
    if not path.exists() or path.read_bytes() != value:
        path.write_bytes(value)
