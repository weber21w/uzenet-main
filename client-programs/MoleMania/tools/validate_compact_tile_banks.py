#!/usr/bin/env python3
"""Validate the compact Mode 14 background tile banks and remapped maps."""

from __future__ import annotations

import hashlib
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "data"
MANIFEST = json.loads((DATA / "compact_tile_banks_manifest.json").read_text())


def parse_arrays(path: Path) -> dict[str, list[int]]:
    text = path.read_text()
    arrays: dict[str, list[int]] = {}
    pattern = re.compile(
        r"static\s+const\s+[^;=\n]+?\b(\w+)\s*\[\s*\]\s*"
        r"(?:PROGMEM\s*)?=\s*\{(.*?)\};",
        re.DOTALL,
    )
    for match in pattern.finditer(text):
        name = match.group(1)
        body = re.sub(r"/\*.*?\*/", "", match.group(2), flags=re.DOTALL)
        body = re.sub(r"//.*", "", body)
        tokens = re.findall(r"0x[0-9A-Fa-f]+|-?\d+", body)
        arrays[name] = [int(token, 0) & 0xFF for token in tokens]
    return arrays


def main() -> None:
    arrays: dict[str, list[int]] = {}
    for path in DATA.glob("*.inc"):
        arrays.update(parse_arrays(path))

    tile_size = MANIFEST["tile_size"]
    max_rom_tiles = MANIFEST["max_rom_tiles"]
    banks: dict[str, list[bytes]] = {}

    for name, expected_count in MANIFEST["banks"].items():
        values = arrays.get(name)
        if values is None:
            raise AssertionError(f"missing compact bank: {name}")
        if len(values) % tile_size:
            raise AssertionError(f"{name} byte count is not tile aligned")
        tiles = [
            bytes(values[offset : offset + tile_size])
            for offset in range(0, len(values), tile_size)
        ]
        if len(tiles) != expected_count:
            raise AssertionError(
                f"{name} has {len(tiles)} tiles, expected {expected_count}"
            )
        if len(tiles) > max_rom_tiles:
            raise AssertionError(
                f"{name} has {len(tiles)} tiles, Mode 14 permits {max_rom_tiles}"
            )
        if len(set(tiles)) != len(tiles):
            raise AssertionError(f"{name} still contains duplicate tiles")
        banks[name] = tiles

    for map_name, expected in MANIFEST["maps"].items():
        values = arrays.get(map_name)
        if values is None:
            raise AssertionError(f"missing remapped array: {map_name}")
        if len(values) != expected["entries"]:
            raise AssertionError(
                f"{map_name} has {len(values)} entries, expected {expected['entries']}"
            )
        bank = banks[expected["bank"]]
        if values and max(values) >= len(bank):
            raise AssertionError(
                f"{map_name} references tile {max(values)}, bank has {len(bank)}"
            )
        expanded = b"".join(bank[index] for index in values)
        digest = hashlib.sha256(expanded).hexdigest()
        if digest != expected["sha256"]:
            raise AssertionError(f"{map_name} no longer reconstructs the original pixels")

    compact_bytes = sum(len(tiles) * tile_size for tiles in banks.values())
    if compact_bytes != MANIFEST["compact_background_bytes"]:
        raise AssertionError("compact background byte count changed")

    saved = MANIFEST["original_background_bytes"] - compact_bytes
    if saved != MANIFEST["saved_bytes"]:
        raise AssertionError("reported compact-bank saving is inconsistent")

    print(f"PASS {len(banks)} compact background tile banks")
    print(f"PASS {len(MANIFEST['maps'])} remapped maps reconstruct original pixels")
    print(f"PASS background graphics reduced by {saved} bytes")
    print(f"PASS largest bank is {max(len(tiles) for tiles in banks.values())}/{max_rom_tiles} tiles")


if __name__ == "__main__":
    main()
