#!/usr/bin/env python3
"""Extract FLOAT/END source and exact row-major ORSPRITE records from Disk 2."""
import hashlib
import json
from pathlib import Path
from apple2_dos33_extract import catalog, extract_one
from mecc_ima_preview import parse_ima
from mecc_pck_decode import decode_pck, colmajor_to_rowmajor, hgr_rgb

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'data/generated/raft'
TOKENS = [
    'END','FOR','NEXT','DATA','INPUT','DEL','DIM','READ','GR','TEXT','PR#','IN#','CALL','PLOT','HLIN','VLIN',
    'HGR2','HGR','HCOLOR=','HPLOT','DRAW','XDRAW','HTAB','HOME','ROT=','SCALE=','SHLOAD','TRACE','NOTRACE','NORMAL','INVERSE','FLASH',
    'COLOR=','POP','VTAB','HIMEM:','LOMEM:','ONERR','RESUME','RECALL','STORE','SPEED=','LET','GOTO','RUN','IF','RESTORE','&',
    'GOSUB','RETURN','REM','STOP','ON','WAIT','LOAD','SAVE','DEF','POKE','PRINT','CONT','LIST','CLEAR','GET','NEW',
    'TAB(','TO','FN','SPC(','THEN','AT','NOT','STEP','+','-','*','/','^','AND','OR','>','=','<',
    'SGN','INT','ABS','USR','FRE','SCRN(','PDL','POS','SQR','RND','LOG','EXP','COS','SIN','TAN','ATN','PEEK',
    'LEN','STR$','VAL','ASC','CHR$','LEFT$','RIGHT$','MID$']


def basic_listing(raw):
    end = int.from_bytes(raw[:2], 'little')+2
    pos = 2
    lines = []
    while pos+4 <= end and int.from_bytes(raw[pos:pos+2], 'little'):
        number = int.from_bytes(raw[pos+2:pos+4], 'little'); pos += 4
        text = ''; quoted = False; remark = False
        while pos < end and raw[pos]:
            value = raw[pos]; pos += 1
            if value == 34: quoted = not quoted
            if value >= 128 and not quoted and not remark:
                if value-128 >= len(TOKENS): raise ValueError('unknown Applesoft token')
                text += ' '+TOKENS[value-128]+' '
                remark = value == 0xb2
            else: text += chr(value)
        pos += 1
        lines.append(f'{number} {text}')
    return '\n'.join(lines)+'\n'


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    disk = (ROOT / 'reference/disks/Oregon_Trail_Disk_2_of_2.dsk').read_bytes()
    entries = {e['name']: e for e in catalog(disk)}
    for name in ('FLOAT', 'END.LIB', 'WIN'):
        raw, _ = extract_one(disk, entries[name])
        (OUT / (name+'.basic.txt')).write_text(basic_listing(raw))
    data = bytearray(); parts = []
    for name in ('RIVER.PCK','L16.PCK','L17.PCK'):
        original, _ = extract_one(disk, entries[name])
        raw, _ = decode_pck(original)
        linear = colmajor_to_rowmajor(raw)
        parts.append(dict(name=name, offset=len(data), length=len(linear), sha256=hashlib.sha256(linear).hexdigest()))
        data += linear
        hgr_rgb(raw).save(OUT / (name+'.png'))
    original, _ = extract_one(disk, entries['ORSPRITE.IMA'])
    assert original == (ROOT / 'reference/extracted/side2/ORSPRITE.IMA').read_bytes()
    (OUT / 'ORSPRITE.IMA').write_bytes(original)
    base = len(data); data += original
    records = parse_ima(OUT / 'ORSPRITE.IMA')
    dimensions = [(6,28),(6,28),(5,14),(5,14),(6,25),(6,34)]
    offsets = []; widths = []; heights = []
    for (index, flag, offset, record), expected in zip(records, dimensions):
        width, height = record[:2]
        assert flag and (width,height) == expected and len(record) == 2+width*height
        offsets.append(base+offset+2); widths.append(width); heights.append(height)
        # High pointer flag selects raw bitmap storage; DALLESUTIL $3689-$36C9
        # advances the source address by width after each HGR scanline.
        row = record[2:]
        col = bytes(row[y*width+x] for x in range(width) for y in range(height))
        hgr_rgb(col,width,height).save(OUT / f'sprite_{index}.png')
    assert len(records) == 6
    (OUT / 'RAFT.BIN').write_bytes(data)
    (OUT / 'raft_assets.inc').write_text(
        '/* Generated from Disk 2 ORSPRITE raw rows and exact PCK screens. */\n'
        '#include <avr/pgmspace.h>\n'
        f'#define RAFT_ASSET_BYTES {len(data)}u\n'
        '#define RAFT_ASSET_BANK 0u\n#define RAFT_ASSET_BASE 0x4000u\n'
        'static const uint16_t raft_sprite_offset[6] PROGMEM={'+','.join(map(str,offsets))+'};\n'
        'static const uint8_t raft_sprite_width[6] PROGMEM={'+','.join(map(str,widths))+'};\n'
        'static const uint8_t raft_sprite_height[6] PROGMEM={'+','.join(map(str,heights))+'};\n')
    (OUT / 'manifest.json').write_text(json.dumps(dict(total_bytes=len(data), parts=parts,
        sprite_source='reference/extracted/side2/ORSPRITE.IMA', sprite_offset=base,
        sha256=hashlib.sha256(data).hexdigest()), indent=2)+'\n')
    print(f'Raft assets: {len(data)} bytes; six exact raw-row sprites; FLOAT/END/WIN source recovered')


if __name__ == '__main__': main()
