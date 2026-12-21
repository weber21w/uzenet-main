"""Validate every linked descriptor against the packed graphics and bounds."""
import json
from pathlib import Path
out=Path(__file__).resolve().parents[1]/'build/audio-fifo'
meta=json.loads((out/'assets.json').read_text())
records=json.loads((out/'frames.json').read_text())['records']
symbols={p[-1]:int(p[0],16) for line in (out/'SFA2-walk.sym').read_text().splitlines()
         if len(p:=line.split()) in (3,4)}
rom=(out/'SFA2-walk.bin').read_bytes();pack=(out/'WALK.DAT').read_bytes()
table=meta['frame_table_offset']
images=[dict(r,width=32,height=meta['sprite_height']) for r in meta['sprites']]+meta['pose_library']
for i,record in enumerate(records):
    raw=bytes(record)
    assert pack[table+i*14:table+i*14+12]==raw[:11]+raw[30:31],('Linked ABI mismatch',i)
    index=int.from_bytes(pack[table+i*14+12:table+i*14+14],'little')
    image_index=meta['row_bounds_indices'].index(index)
    image=images[image_index];mirror=images[image_index+1]
    address=int.from_bytes(raw[:3],'little');width,height=raw[3:5]
    assert address==image['offset'] and (width,height)==(image['width'],image['height'])
    assert mirror['offset']==address+width*height//2, ('Noncontiguous facing pair',i,image)
    assert raw[7]>0 and int.from_bytes(raw[8:10],'little')<len(records)
    assert raw[10]&128 and raw[11]==0 and raw[12:28]==bytes(16)
    assert raw[28:30]==b'\xff\xff'
    for flipped in range(2):
        start=meta['row_bounds_offset']+(index+flipped*((height+7)//8))*16
        edges=pack[start:start+height*2]
        assert len(edges)==height*2
        assert all(0<=a<=b<=width and not (a|b)&1 for a,b in zip(edges[::2],edges[1::2]))
# Check every roster bank, including alternate colors, against an independent
# pixel mirror. The descriptor's implicit mirror address is part of the ABI.
banks={};facing_pairs=0
for image,mirror in zip(meta['pose_library'][::2],meta['pose_library'][1::2]):
    fighter=image['fighter'];w=image['width']//2;h=image['height']
    offset=image['offset']-meta['sprite_offset'];size=w*h
    assert mirror['offset']==image['offset']+size, (fighter,image['pose'])
    for palette in ('normal','alternate'):
        key=(fighter,palette)
        if key not in banks:banks[key]=(out/f'fighter-{fighter}-{palette}.bin').read_bytes()
        bank=banks[key];raw=bank[offset:offset+size]
        expected=bytes(((b&15)<<4)|(b>>4) for y in range(h)
                       for b in reversed(raw[y*w:(y+1)*w]))
        assert bank[offset+size:offset+size*2]==expected, (fighter,image['pose'],palette)
    facing_pairs+=1
report=dict(passed=True,facing_pairs_verified=facing_pairs,linked_records_verified=len(records),record_bytes=14,wire_record_bytes=32,
            descriptor_flash_bytes=0,descriptor_spi_bytes=len(records)*14,bounds_flash_bytes=0)
(out/'frame-descriptor-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
