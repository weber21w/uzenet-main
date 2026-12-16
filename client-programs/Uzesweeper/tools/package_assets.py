#!/usr/bin/env python3
"""Concatenate the linked bitmap/music/wave assets into packrom's payload."""
import struct
import re
import subprocess
import sys
import tempfile
from pathlib import Path

elf, output = map(Path, sys.argv[1:])
names = ["GameTiles", "TitleTiles", "GameSprites", "waves"] + [f"Song{i}" for i in range(1, 6)]
symbols = {}
wave_source = Path(__file__).resolve().parents[1] / "data/sound/sounds.inc"
wave_bytes = bytes(int(value.strip(), 0) for line in wave_source.read_text().splitlines()
                   if (match := re.match(r"\s*\.byte\s+([^;]+)", line))
                   for value in match[1].split(","))
for line in subprocess.check_output(["avr-nm", "-S", str(elf)], text=True).splitlines():
    parts = line.split()
    if len(parts) == 4 and parts[3] in names:
        symbols[parts[3]] = (int(parts[0], 16), int(parts[1], 16))
    elif len(parts) == 3 and parts[2] == "waves":
        symbols["waves"] = (int(parts[0], 16), len(wave_bytes))
assert set(symbols) == set(names), "Missing linked assets"
with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / "flash.bin"
    subprocess.run(["avr-objcopy", "-O", "binary", "-R", ".eeprom", str(elf), str(binary)], check=True)
    flash = binary.read_bytes()
    assert len(flash) <= 61440, "Application overlaps the Uzebox bootloader"
header = bytearray(b"UZSWAS01" + struct.pack("<H", len(names)))
payload = bytearray()
offset = len(header) + len(names) * 24
for name in names:
    address, size = symbols[name]
    data = flash[address:address + size]
    assert len(data) == size
    if name == "waves":
        assert data == wave_bytes
    header += struct.pack("<16sII", name.encode(), offset + len(payload), size)
    payload += data
output.write_bytes(header + payload)
