"""Generate AVR sources reading duplicate lookup data from the cached PRG.

Only the listed LPM data sites and table declarations change. Original native
sources remain untouched. All bytes already exist in the single UZE payload.
This does not move executable instructions into external memory.
"""
from hashlib import sha256
import json
from pathlib import Path
import re
from rom import ROOT, Rom, source_rom, write_if_changed


TABLES = {
    'gameplay.S': ('.progmem.spy_animation', 5, (
        ('spy_animation_window', 'animation-window.bin', 0x8914, 264),
        ('spy_timer_window', 'timer-window.bin', 0x8331, 256),
        ('spy_boundary_table', 'boundary-table.bin', 0xdaa6, 6))),
    'ppu_tick.S': ('.progmem.spy_nmi_outline', 3, (
        ('spy_nmi_outline', 'nmi-outline.bin', 0x959b, 280),)),
    'graphics.S': ('.progmem.spy_graphics', 4, (
        ('spy_gfx_targets', 'graphics-service-pointers.bin', 0x8f65, 34),
        ('spy_gfx_blocks', 'graphics-block-pointers.bin', 0x91f8, 58))),
}


def h(path): return sha256(Path(path).read_bytes()).hexdigest()


def generate(directory, resident_boundary=False):
    directory = Path(directory).resolve()
    rom_path = source_rom(); rom = Rom.read(rom_path)
    payload_path = ROOT/'data/SpyVsSpy.dat'; payload = payload_path.read_bytes()
    offset = int(re.search(r'^#define SPY_SOURCE_PRG_OFFSET (\w+)$',
        (ROOT/'data/storage.inc').read_text(), re.M)[1], 0)
    assert payload[offset:offset+len(rom.prg)] == rom.prg
    mapping = {}; records = []
    for name, (section, count, tables) in TABLES.items():
        source = ROOT/'src'/name; text = source.read_text(); data_records = []
        marker = f'.section {section},"a",@progbits\n'
        assert text.count(marker) == 1
        # Require the exact declaration, including its source extraction path.
        start = text.index(marker); end = start + len(marker)
        definitions = []
        for label, filename, cpu, size in tables:
            declaration = re.compile(re.escape(label)+r':\s*\.incbin "\.\./data/'+re.escape(filename)+r'"\n')
            match = declaration.match(text, end); assert match, (name, label)
            end = match.end(); original = ROOT/'data'/filename
            raw = original.read_bytes()
            assert len(raw) == size and raw == rom.prg[cpu-0x8000:cpu-0x8000+size]
            assert raw == payload[offset+cpu-0x8000:offset+cpu-0x8000+size]
            keep=resident_boundary and label=='spy_boundary_table'
            definitions.append(marker+match[0] if keep else f'.equ {label},0x{cpu:04x}\n')
            data_records.append(dict(label=label, extracted=str(original), sha256=h(original),
                source_cpu_address=cpu, rom_file_offset=16+cpu-0x8000,
                spi_address=offset+cpu-0x8000, bytes=size, resident=keep))
        text = text[:start]+''.join(definitions)+text[end:]
        pattern = re.compile(r'(?m)^    lpm r(\d+),Z(\+?)$')
        sites = list(pattern.finditer(text))
        assert len(sites) == count, (name, len(sites))
        assert all(int(m[1]) not in (0, 30, 31) for m in sites)
        # The original native boundary function already bounds its two table
        # reads to six ROM bytes. Keep that exact code/table when requested;
        # routing these tiny reads through SPI costs more code as well as time.
        if resident_boundary and name=='gameplay.S':
            begin=text.index('spy_boundary_da55:\n')
            end=text.index('.size spy_boundary_da55,',begin)
            assert sum(begin<=m.start()<end for m in sites)==2
        else:begin=end=-1
        text = pattern.sub(lambda m: m[0] if begin<=m.start()<end else
            f'    SPY_ROM_LPM r{m[1]},{int(bool(m[2]))}', text)
        text = '/* Generated cached-PRG lookup form; see manifest.json. */\n#include "rom_lookups.h"\n'+text
        text = text.replace('use a resident data pointer.', 'use an original PRG data pointer.')
        target = directory/name; write_if_changed(target, text)
        mapping[source] = target
        records.append(dict(source=str(source), source_sha256=h(source), generated=str(target),
            generated_sha256=h(target), lpm_sites=count, tables=data_records))
    report = dict(tool_sha256=h(__file__), rom=str(rom_path), rom_sha256=rom.digest,
        payload=str(payload_path), payload_sha256=h(payload_path), prg_payload_offset=offset,
        header_sha256=h(ROOT/'src/rom_lookups.h'), helper_sha256=h(ROOT/'src/rom_lookups.S'),
        storage_metadata_sha256=h(ROOT/'data/storage.inc'), sources=records,
        duplicate_resident_data_bytes=sum(t[3] for _, _, tables in TABLES.values() for t in tables)-(6 if resident_boundary else 0),
        appended_payload_changed=False, executable_code_external=False,
        resident_native_table_bytes=6 if resident_boundary else 0,
        production_timing_qualified=False)
    write_if_changed(directory/'manifest.json', json.dumps(report, indent=2)+'\n')
    return mapping, report


if __name__ == '__main__':
    import argparse
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--directory', type=Path, default=ROOT/'data/native/rom-lookups')
    _, report = generate(p.parse_args().directory)
    print(f"Generated {len(report['sources'])} sources; {report['duplicate_resident_data_bytes']} duplicate data bytes")
