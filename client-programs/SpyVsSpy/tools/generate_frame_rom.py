#!/usr/bin/env python3
"""Keep frequently interleaved original ROM tables resident, without changing data."""
import json
from hashlib import sha256
from pathlib import Path
from rom import ROOT, Rom, source_rom, write_if_changed


def generate(include_room=False):
    path = source_rom()
    rom = Rom.read(path)
    directory = ROOT / 'data/frame-rom'
    ranges = ([(0x9780, 0x9880)] if include_room else []) + [(0xc080, 0xc140), (0xdbe0, 0xdc00)]
    rows = []
    for start, end in ranges:
        output = directory / f'{start:04x}.bin'
        data = rom.prg[start - 0x8000:end - 0x8000]
        write_if_changed(output, data)
        rows.append(dict(cpu_start=start, cpu_end=end, rom_offset=16+start-0x8000,
                         output=str(output.relative_to(ROOT)), length=len(data),
                         sha256=sha256(data).hexdigest()))
    write_if_changed(directory / 'manifest.json', json.dumps(dict(
        generator_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),
        source=str(path.relative_to(ROOT)), rom_sha256=rom.digest,
        resident_bytes=sum(r['length'] for r in rows), ranges=rows), indent=2)+'\n')


if __name__ == '__main__':
    generate()
