"""Extract the original game metasprites and expand $8A19 draw commands.

$8AC7 indexes the pointer table at $A865. Its first target is $A95D, which
also bounds the 124-entry table. All 124 records tile the source interval
$A95D..$BE14 without gaps. Records contain dx,dy,attribute,CHR tile quads,
terminated by dx=$80, as consumed by $916A. Command IDs $00..$D7 select one
or two of these records through the original $8AE2/$8A91 tables.
"""
import json
import struct


def extract_metasprites(rom):
    def byte(address):
        if not 0x8000 <= address <= 0xffff:
            raise ValueError(f"Metasprite pointer outside source ROM: {address:04X}")
        return rom.prg[address-0x8000]
    def word(address):
        return byte(address) | (byte(address+1) << 8)
    table, start, count = 0xa865, 0xa95d, 124
    assert table+count*2 == start
    records = []
    for index in range(count):
        address = word(table+index*2)
        pointer, quads = address, []
        while byte(pointer) != 0x80:
            if len(quads) >= 64:
                raise ValueError(f"Metasprite {index} exceeds source OAM capacity")
            quads.append([byte(pointer+i) for i in range(4)])
            pointer += 4
        records.append({"id": index, "source": address, "end": pointer+1, "quads": quads})
    intervals = sorted((r["source"], r["end"]) for r in records)
    assert intervals[0][0] == start and intervals[-1][1] == 0xbe15
    assert all(end == following for (_, end), (following, _) in zip(intervals, intervals[1:])), "Metasprite data gaps/overlaps"
    raw = rom.prg[start-0x8000:0xbe15-0x8000]
    data_offset = 16+count*2
    catalog = (struct.pack("<8sHHI", b"SPYMETA\0", 1, count, data_offset) +
               b"".join(struct.pack("<H", r["source"]-start+data_offset) for r in records) + raw)
    commands = []
    for command in range(0xd8):
        pair = None
        if command < 0x3b:
            single = command
        elif command < 0x40:
            pair = command-0x3b
        elif command < 0x51:
            single = command
        elif command < 0x57:
            pair = command-0x4c
        elif command < 0x62:
            single = command
        elif command < 0x92:
            pair = command-0x57
        elif command < 0xaa:
            single = command-0x30
        elif command < 0xba:
            pair = command-0x6f
        elif command < 0xbc:
            single = command-0x40
        elif command < 0xca:
            pair = command-0x71
        elif command < 0xd6:
            single = byte(0x8a91+command-0xca)
        else:
            pair = command-0x7d
        selected = [byte(0x8ae2+pair*2), byte(0x8ae3+pair*2)] if pair is not None else [single]
        assert all(index < count for index in selected), (command, selected)
        commands.append(selected)
    command_data = b"".join(bytes([selected[0], selected[1] if len(selected) == 2 else 255]) for selected in commands)
    metadata = {"pointer_table": table, "record_data_start": start, "record_data_end_exclusive": 0xbe15,
                "records": records, "commands": commands,
                "catalog_format": "SPYMETA\\0, u16 version, u16 count, u32 data offset; count u16 file-relative record offsets; raw source records",
                "command_format": "216 pairs of u8 record IDs; second=$FF for a single record"}
    files = {"metasprites/catalog.bin": catalog, "metasprites/commands.bin": command_data,
             "metasprites/source-pointers.bin": rom.prg[table-0x8000:start-0x8000],
             "metasprites/catalog.json": (json.dumps(metadata, indent=2)+"\n").encode()}
    summary = {"records": count, "draw_commands": len(commands), "catalog_bytes": len(catalog),
               "source_pointer_table": table, "source_record_range": [start, 0xbe15],
               "maximum_sprites_per_record": max(len(r["quads"]) for r in records)}
    return files, summary
