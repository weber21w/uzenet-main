"""Renderer-independent room geometry from the original ROM's loader.

Room snapshots stop before post-load event/entity processing. All authored
streams (including alternate/unreferenced ones) are retained. Indoor graphics
and palette bindings depend on map context and are not guessed here.
"""
import hashlib
import json
from pathlib import Path
import re
import struct
import sys
from collections import Counter
from PIL import Image
from gb_offline import GB
from export_ladx import SRC, bytes_in
from audit_ladx_capacity import blocks
from ladx_rooms import assembly_bytes, section as asm_section

ROOT=SRC.parent.parent
OUT=ROOT/'default/world'
sys.path.insert(0,str(SRC.parent/'tools'))
from generate_map_data import map_descriptors
from lib.map_parser import MapParser


def expand(rom,room,group,index,status=0):
    g=GB(rom)
    g.bank=room.address//16384
    g.setpair(0,room.address%16384+16384)
    g.mem[0xFFF6]=index
    g.mem[0xFFF7]=context(group,index)
    g.mem[0xFFF8]=status
    g.mem[0xFFFE]=1
    g.mem[0xFFE8]=g.bank
    g.mem[0xDBA5]=int(group!=0)
    g.mem[0xD700:0xD800]=bytes([255])*256
    # Run only parseRoomHeader through the end of its object-command loop.
    g.run(0x323A,0x328E)
    plane=bytes(g.mem[0xD711+y*16+x] for y in range(8) for x in range(10))
    return plane,g


def context(group,index):
    return 0x10 if group==2 and index==0xB5 else (0,0,6,255)[group]


def tilemap(objects,lookup):
    out=bytearray(320)
    for pos,obj in enumerate(objects):
        for q in range(4):
            out[(pos//10*2+q//2)*20+(pos%10*2+q%2)]=lookup[obj*4+q]
    return bytes(out)


def export():
    rom_path=ROOT/'assets/linksawakening.gbc'
    rom=rom_path.read_bytes()
    if hashlib.md5(rom).hexdigest()!='07c211479386825042efb4ad31bb525f':
        raise ValueError('Expected English DX 1.0 ROM; routine addresses are revision-specific')
    OUT.mkdir(parents=True,exist_ok=True)
    lookups=[bytes_in((SRC/f'data/objects_tilemaps/{name}.asm').read_text())
             for name in ('overworld.cgb','indoor.cgb','indoor.cgb','color_dungeon')]
    assert [len(t) for t in lookups]==[1024,944,944,884]
    overlays={}
    for p in (SRC/'data/rooms_gbc_overlays').glob('*.asm'):
        for name,body in blocks(p.read_text()):
            if re.fullmatch(r'RoomGBCOverlay[0-9A-F]{2}(?:Alt)?',name):
                data=bytes_in(body.split('; Unused, padding')[0])
                assert len(data)==80
                overlays[name]=bytes(data)
    records=[]; slots=[]; blobs=bytearray(); errors=[]
    alternates={}
    for name,lo,hi in re.findall(r'ld\s+bc,\s*((?:Overworld|IndoorsA)[0-9A-F]{2}Alt).*?;;[^\n]*?\$01 \$([0-9A-F]{2}) \$([0-9A-F]{2})',
                               (SRC/'code/bank0.asm').read_text()):
        index=int(name[-5:-3],16)
        bank=(9 if index<128 else 26) if name.startswith('Overworld') else 10
        alternates[bank*16384+int(hi+lo,16)-16384]=(name,index)
    for group,desc in enumerate(map_descriptors):
        parser=MapParser(str(rom_path),desc)
        by_address={}
        indices={}
        for ptr in parser.room_pointers:
            room=parser.room_for_pointer(ptr)
            slots.append(dict(group=desc.name,index=ptr.index,address=ptr.address,
                              valid=room is not None))
            if room is not None: indices.setdefault(room.address,[]).append(ptr.index)
        for section in parser.rooms_parsers:
            for room in section.rooms:
                ids=indices.get(room.address,[])
                # Alternate named streams need the corresponding original ID.
                label,index=alternates.get(room.address,(room.label,ids[0] if ids else 0))
                empty=room.animation_id is None
                states=[]
                try:
                    for status in (() if empty else (0,255)):
                        objects,g=expand(rom,room,group,index,status)
                        cells=tilemap(objects,lookups[3 if group==2 and index==0xB5 else group])
                        payload=objects+cells
                        offset=len(blobs); blobs.extend(payload)
                        states.append(dict(room_status=status,offset=offset,bytes=len(payload),
                                           sha256=hashlib.sha256(payload).hexdigest(),steps=g.steps))
                except Exception as exc:
                    errors.append(dict(group=desc.name,label=room.label,address=room.address,error=str(exc)))
                record=dict(group=desc.name,label=label,address=room.address,indices=ids,empty=empty,
                            context_map_id=context(group,index),animation=room.animation_id,
                            template=room.template,floor=room.floor_tile,
                            commands=room.objects,warps=[o for o in room.objects if o[0]&0xFC==0xE0],
                            states=states)
                by_address[room.address]=len(records); records.append(record)
        for slot in slots:
            if slot['group']==desc.name and slot['valid']: slot['record']=by_address[slot['address']]
    # Overworld visual overlays are separate from physical object planes.
    overlay_data=bytearray(); overlay_records=[]
    for name,objects in overlays.items():
        offset=len(overlay_data); overlay_data.extend(objects+tilemap(objects,lookups[0]))
        overlay_records.append(dict(label=name,offset=offset,bytes=400))
    (OUT/'ROOMS.BIN').write_bytes(blobs)
    # A fixed slot directory avoids embedding 800 flash pointers in firmware.
    # Slot order: OW 256, Indoor A 256, Indoor B 256, Color 32. Two LE32 offsets
    # per slot, status 00 then FF. Offsets are absolute within WORLD.DAT.
    room_base=32+len(slots)*8
    directory=bytearray()
    for slot in slots:
        states=records[slot['record']]['states'] if slot['valid'] else []
        for n in range(2):
            directory.extend(struct.pack('<I',room_base+states[n]['offset'] if states else 0xFFFFFFFF))
    header=struct.pack('<4sHHIII12x',b'WLD1',len(slots),400,32,room_base,room_base+len(blobs))
    (OUT/'WORLD.DAT').write_bytes(header+directory+blobs)
    physics=b''.join(assembly_bytes(asm_section('data/objects/physics.asm',label)) for label in
                   ('OverworldObjectPhysicFlags','Indoors1ObjectPhysicFlags','Indoors2ObjectPhysicFlags'))
    assert len(physics)==768
    (OUT/'PHYSICS.BIN').write_bytes(physics)
    (OUT/'OVERLAYS.BIN').write_bytes(overlay_data)
    # Renderer-independent source 2bpp pixels; grayscale index 0 is black,
    # index 3 white. Runtime-specific color-index remapping belongs downstream.
    graphics=bytearray(); sheets=[]; skipped=[]
    for path in sorted((SRC/'gfx').rglob('*.png')):
        im=Image.open(path).convert('RGB')
        pixels=list(im.getdata())
        colors=set(pixels)
        if im.width%8 or im.height%8 or not colors<={(v,v,v) for v in (0,85,170,255)}:
            skipped.append(str(path.relative_to(SRC))); continue
        offset=len(graphics)
        for ty in range(0,im.height,8):
            for tx in range(0,im.width,8):
                for y in range(8):
                    for x in (0,4):
                        graphics.append(sum((pixels[(ty+y)*im.width+tx+x+i][0]//85)<<(6-2*i) for i in range(4)))
        sheets.append(dict(source=str(path.relative_to(SRC)),offset=offset,bytes=len(graphics)-offset,
                           width=im.width,height=im.height,tiles=im.width*im.height//64))
    (OUT/'GRAPHICS.BIN').write_bytes(graphics)
    # Preserve palette/attribute/entity metadata without tying it to a renderer.
    metadata={}
    for folder in ('object_attributes','palettes','rooms_gfx','entities','maps'):
        metadata[folder]={str(p.relative_to(SRC/'data')):p.read_text() for p in sorted((SRC/'data'/folder).rglob('*.asm'))}
    (OUT/'source-metadata.json').write_text(json.dumps(metadata,indent=2)+'\n')
    manifest=dict(version=1,rom_sha256=hashlib.sha256(rom).hexdigest(),
        record_layout='80 physical object IDs + 320 original CGB tile IDs; row-major',
        scope='Room-loader snapshots at status 00 and FF, before post-load events. Indoor context is representative, not all map-dependent states. Tile IDs still require graphics/attribute/palette bindings.',
        slots=slots,rooms=records,overlays=overlay_records,graphics=sheets,skipped_graphics=skipped,errors=errors,
        sizes=dict(rooms=len(blobs),overlays=len(overlay_data),graphics=len(graphics)),
        summary=dict(pointer_slots=len(slots),valid_slots=sum(s['valid'] for s in slots),
                     authored_streams=len(records),snapshots=sum(len(r['states']) for r in records),
                     overlays=len(overlay_records),graphics_sheets=len(sheets),errors=len(errors)))
    (OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print(json.dumps(dict(summary=manifest['summary'],sizes=manifest['sizes'],errors=errors,skipped_graphics=skipped),indent=2))
    if errors: raise RuntimeError('Incomplete room export; see manifest errors')


if __name__=='__main__': export()
