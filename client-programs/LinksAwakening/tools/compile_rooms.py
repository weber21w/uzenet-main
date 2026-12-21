"""Compile context-bound DX room assets for SD/SPI, independently of video code.

English DX 1.0 only. Static pre-event geometry, initial palettes and spritesheet
loads; does not execute entities or pretend their runtime OAM limits are known.
"""
import argparse
from collections import defaultdict
import hashlib
import json
from pathlib import Path
import re
import struct
from PIL import Image, ImageDraw
from export_ladx import ROOT, SRC, dac, rgb_dac
from audit_ladx_capacity import blocks
from room_assets import AssetGB, pixels, orient, pack2, rgb555
from room_animation import capture
from compact_room_animation import compact

OUT = ROOT / 'default/rooms'
GROUPS = ('overworld', 'indoors_a', 'indoors_b', 'color_dungeon')
PREFIX = ('Overworld', 'IndoorsA', 'IndoorsB', 'ColorDungeon')


def group_for(map_id):
    return 3 if map_id == 255 else 2 if 6 <= map_id < 26 else 1


def contexts(world):
    """Keep provenance; a room can legitimately have several map contexts."""
    found = defaultdict(lambda: defaultdict(set))
    for i in range(256):
        found[0, i][0, 0].add('overworld')
    for i in range(22):
        found[3, i][255, 0].add('color dungeon layout')
    for label, body in blocks((SRC/'data/maps/layouts.asm').read_text()):
        layout = int(label.removeprefix('MapLayout'))
        if layout not in (*range(9), 10, 12):
            continue
        map_id = 6 if layout == 12 else layout
        for line in body.splitlines():
            line = line.split(';')[0]
            if 'db ' not in line:
                continue
            for value in re.findall(r'\$([0-9A-Fa-f]{2})', line):
                found[group_for(map_id), int(value, 16)][map_id, 0].add(label)
    # Warp category 2 establishes side-view. Layout membership alone does not.
    sideviews = set()
    for record in world['rooms']:
        for cat, map_id, room, x, y in record['warps']:
            cat &= 3
            if cat not in (1, 2):
                continue
            key = (group_for(map_id), room)
            found[key][map_id, 2 if cat == 2 else 0].add('warp from '+record['label'])
            if cat == 2:
                sideviews.add((key, map_id))
    for key, map_id in sideviews:
        plain = found[key].get((map_id, 0), set())
        if plain and all(s.startswith('MapLayout') or s == 'color dungeon layout' for s in plain):
            del found[key][map_id, 0]
    # Explicit room/map branches in GetBGAttributesAddressForObject.
    for room,map_id in ((0xC0,0x11),(0xC1,0x11),(0x6F,0x16),(0x7F,0x16)):
        found[2,room][map_id,0].add('explicit map/room branch in object_attributes.asm')
    # Duplicate pointer slots have exactly the same authored room stream.
    for slot in world['slots']:
        key=(GROUPS.index(slot['group']),slot['index'])
        if not slot['valid'] or found.get(key):
            continue
        for peer in world['slots']:
            other=(GROUPS.index(peer['group']),peer['index'])
            if peer['group']==slot['group'] and peer['address']==slot['address'] and found.get(other):
                for binding in found[other]:
                    found[key][binding].add('shared room pointer with '+str(other))
                break
    # For maps >= 0B, wIndoorRoom is the raw room ID and ordinary transitions
    # use an 8-column grid. Infer only unbound rooms with matching open edges;
    # preserve this weaker evidence rather than claiming an authored warp.
    raw=(ROOT/'default/world/ROOMS.BIN').read_bytes()
    physics=(ROOT/'default/world/PHYSICS.BIN').read_bytes()
    slots={(GROUPS.index(s['group']),s['index']):s for s in world['slots'] if s['valid']}
    def edge(key, direction):
        record=world['rooms'][slots[key]['record']]
        if not record['states']:
            return set()
        cells=([y*10+9 for y in range(8)], [y*10 for y in range(8)],
               list(range(10)), list(range(70,80)))[direction]
        opened=set()
        for state in record['states']:
            objects=raw[state['offset']:state['offset']+80]
            for i,pos in enumerate(cells):
                obj=objects[pos]; flag=physics[256+obj]
                if flag in (0,5,6,9) or 0xF0<=obj<=0xFB:
                    opened.add(i)
        return opened
    changed=True
    while changed:
        additions=[]
        for (group,room),bindings in list(found.items()):
            if group not in (1,2) or (group,room) not in slots:
                continue
            for direction,delta in enumerate((1,-1,-8,8)):
                if direction<2 and room%8==(7 if direction==0 else 0):
                    continue
                target=(group,room+delta)
                if target not in slots or found.get(target):
                    continue
                if not edge((group,room),direction) & edge(target,direction^1):
                    continue
                for binding in bindings:
                    if 11<=binding[0]<32:
                        additions.append((target,binding,f'open-edge inference from {group}:{room:02X}'))
        changed=bool(additions)
        for key,binding,evidence in additions:
            found[key][binding].add(evidence)
    return found


def entities():
    constants = {}
    for path in (SRC/'constants').glob('*.asm'):
        constants.update((name, int(value,16)) for name,value in re.findall(
            r'DEF\s+(ENTITY_\w+)\s+EQU\s+\$([0-9A-Fa-f]+)', path.read_text(encoding='utf-8')))
    result = {}
    for group, name in enumerate(GROUPS):
        for label, body in blocks((SRC/f'data/entities/{name}.asm').read_text()):
            match = re.fullmatch(PREFIX[group]+r'([0-9A-F]{2})Entities', label)
            if not match:
                continue
            result[group, int(match[1],16)] = [dict(y=int(y,16), x=int(x,16),
                type=typ, id=constants[typ]) for y,x,typ in re.findall(
                r'^\s*entity\s+\$([\dA-Fa-f]+),\s*\$([\dA-Fa-f]+),\s*(ENTITY_\w+)', body, re.M)]
    return result


def load(rom, record, group, room, map_id, side, status=0, inherited=0, equipped=True):
    g = AssetGB(rom)
    for addr, value in {0xFFF6:room, 0xFFF7:map_id, 0xFFF8:status,
                        0xFFF9:side, 0xFFFE:1, 0xDBA5:int(group!=0),
                        0xFF9D:255, 0xC125:4, 0xDB4E:int(equipped), 0xDB44:int(equipped),
                        0xFF94:inherited}.items():
        g.write(addr, value)
    # Status FF is an explicit extraction scenario, not a reachable save state.
    for addr in range(0xD800, 0xDB00):
        g.write(addr, status)
    g.bank = record['address']//16384
    g.mem[0xFFE8] = g.bank
    g.setpair(0, record['address']%16384+16384)
    g.run(0x323A, 0x328E)
    physical = bytes(g.read(0xD711+y*16+x) for y in range(8) for x in range(10))
    if group == 0:
        g.call(0x6DAF, 0x20)
        objects = bytes(g.wram[2][0x711+y*16+x] for y in range(8) for x in range(10))
    else:
        objects = physical
    g.call(0x0D1E)
    selected = g.mem[0xFF94]
    g.call(0x2BCF)
    # Base inventory graphics happen to cover this region but are not valid
    # room art. Missing region-specific/switch/side-view loads must fail.
    g.written[0][0x1000:0x1100]=bytes(256)
    g.call(0x2C28 if group else 0x2D2D)
    inherited_source=None
    if group==2 and map_id==8 and room==0x76:
        # Egg exit 76 shares its stream with entry 70, but its FF tileset
        # selector retains the entry art while traversing the maze.
        inherited_source='Wind Fish egg entry 70, tileset 0C'
        g.bank=0x2D
        g.setpair(2,0x5C00); g.setpair(1,0x9000); g.setpair(0,256)
        g.call(0x2914)
    g.call(0x2E73)
    if group and g.mem[0xD6FA]:
        # World-load handler starts at stage 5; stages 7 and 9 publish the
        # final raised/lowered block graphics, without toggling the switch.
        for stage in (7,9):
            g.r[7]=stage
            g.call(0x1ED7)
    # Room-specific loading can overwrite the animated slots; refresh them.
    g.bank = 0x2C
    g.mem[0xFFA6] = g.mem[0xFFA7] = 0
    g.call(0x1BD2)
    startup_frames=0
    if g.mem[0xFFA4]==7 and not all(g.written[0][0x10C0:0x1100]):
        # Dungeon-2 animation first initializes tiles 0C..0F at counter 3.
        # Room loading spans VBlanks; settle that load before its first image.
        for frame in (1,2,3):
            g.mem[0xFFA6]=frame
            g.call(0x1BD2,0x2C)
        startup_frames=3
    g.call(0x40DB, 0x21)
    palette = bytes(g.mem[0xDC10:0xDC90])
    # Execute the original object writer: both tile IDs and attribute bank.
    for pos in range(80):
        g.setpair(2, 0xD711+pos//10*16+pos%10)
        g.setpair(1, 0x9800+pos//10*64+pos%10*2)
        g.call(0x3018 if group else 0x300E)
    ids = bytes(g.vram[0][0x1800+y*32+x] for y in range(16) for x in range(20))
    attrs = bytes(g.vram[1][0x1800+y*32+x] for y in range(16) for x in range(20))
    tile_pixels = []
    missing = set()
    for tile, attr in zip(ids, attrs):
        bank = (attr >> 3) & 1
        addr = 0x1000 + (tile if tile < 128 else tile-256)*16
        if not all(g.written[bank][addr:addr+16]):
            missing.add((bank,tile))
        tile_pixels.append(orient(pixels(g.vram[bank][addr:addr+16]), attr))
    g.call(0x4146, 2)
    return dict(g=g, physical=physical, objects=objects, ids=ids, attrs=attrs,
                tiles=tile_pixels, palettes=palette, tileset=selected,
                music=g.mem[0xD368], missing=sorted(missing),
                startup_frames=startup_frames,inherited_source=inherited_source)


def pack_room(asset, placed, warps):
    unique = list(dict.fromkeys(pack2(t) for t in asset['tiles']))
    index = {tile:i for i,tile in enumerate(unique)}
    refs = b''.join(struct.pack('<H',index[pack2(t)]*16) for t in asset['tiles'])
    base_count=len(unique)
    cycle=capture(asset)
    animation=cycle['frames']
    affected=[]
    for cell,(tile,attr) in enumerate(zip(asset['ids'],asset['attrs'])):
        key=((attr>>3)&1,0x100+(tile if tile<128 else tile-256))
        if key in animation[0]:
            affected.append((cell,key,attr))
    # Raw, scheduled map writes; pre-flipped patterns are already in the bank.
    commands=bytearray(); events=0; max_patches=0
    current={cell:refs[cell*2]|refs[cell*2+1]<<8 for cell,_,_ in affected}
    previous=None
    for frame,snapshot in enumerate(animation):
        if snapshot==previous:
            continue
        previous=snapshot; patches=[]
        for cell,key,attr in affected:
            tile=pack2(orient(pixels(snapshot[key]),attr))
            if tile not in index:
                index[tile]=len(unique); unique.append(tile)
            offset=index[tile]*16
            if current[cell]!=offset or frame in (0,cycle['loop']):
                patches.append((cell,offset)); current[cell]=offset
        if patches:
            commands.extend(struct.pack('<HH',frame,len(patches)))
            for cell,offset in patches:
                commands.extend(struct.pack('<HH',cell,offset))
            events+=1; max_patches=max(max_patches,len(patches))
    anim_meta=struct.pack('<6H',len(animation),cycle['loop'],events,len(affected),max_patches,cycle['verified'])
    animation_data,compact_stats=compact(anim_meta+commands)
    # Full initially loaded sprite region: 128 tiles, color zero transparent.
    # 4bpp lets the future compositor use a separate sprite format.
    sprite_pixels = [pixels(asset['g'].vram[0][i*16:i*16+16]) for i in range(128)]
    sprites = bytes((t[i]<<4)|t[i+1] for t in sprite_pixels for i in range(0,64,2))
    parts = dict(background=b''.join(unique), tilemap=refs,
                 attributes=bytes(a & 0x87 for a in asset['attrs']),
                 palettes_rgb555=asset['palettes'],
                 palettes_dac=bytes(dac(c) for c in rgb555(asset['palettes'])),
                 physical=asset['physical'], visual_objects=asset['objects'],
                 sprites_4bpp=sprites,
                 entities=bytes(v for e in placed for v in (e['y'],e['x'],e['id'])),
                 warps=bytes(v for w in warps for v in w),
                 animation=animation_data)
    data=bytearray(128); sections={}
    for name, blob in parts.items():
        sections[name]=dict(offset=len(data), bytes=len(blob))
        data.extend(blob)
    struct.pack_into('<4sIHHHH',data,0,b'RPK2',len(data),len(unique),len(placed),len(warps),len(parts))
    for i,section in enumerate(sections.values()):
        struct.pack_into('<II',data,16+i*8,section['offset'],section['bytes'])
    return bytes(data), sections, len(unique), dict(initial_patterns=base_count,
        extra_patterns=len(unique)-base_count,affected_cells=len(affected),
        verified_source_frames=cycle['verified'],**compact_stats)


def render(asset, quantized=False):
    palette=rgb555(asset['palettes'][:64])
    if quantized:
        palette=[rgb_dac(dac(c)) for c in palette]
    im=Image.new('RGB',(160,128))
    for n,(tile,attr) in enumerate(zip(asset['tiles'],asset['attrs'])):
        patch=Image.new('RGB',(8,8))
        patch.putdata([palette[(attr&7)*4+p] for p in tile])
        im.paste(patch,(n%20*8,n//20*8))
    return im


def export(limit=None, repair=False):
    rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
    if hashlib.md5(rom).hexdigest() != '07c211479386825042efb4ad31bb525f':
        raise ValueError('Expected English DX 1.0 ROM')
    world=json.loads((ROOT/'default/world/manifest.json').read_text())
    previous=json.loads((OUT/'manifest.json').read_text()) if repair else None
    repair_names={e['name'] for e in previous['errors']} if previous else None
    known=contexts(world); placed=entities()
    music={t['id']:t for t in json.loads((ROOT/'default/music/manifest.json').read_text())['tracks']}
    for folder in ('packs','reference','uzebox'):
        (OUT/folder).mkdir(parents=True,exist_ok=True)
    result=[]; unresolved=[]; errors=[]
    for slot in world['slots']:
        group=GROUPS.index(slot['group']); room=slot['index']
        if not slot['valid']:
            continue
        record=world['rooms'][slot['record']]
        if not record['states']:
            continue
        bindings=known.get((group,room),{})
        if not bindings:
            unresolved.append(dict(group=group,room=room,reason='No map context from layouts or authored warps'))
            continue
        for (map_id,side), evidence in sorted(bindings.items()):
            name=f'{group}_{room:02X}_{map_id:02X}_{side}'
            if repair_names is not None and name not in repair_names:
                continue
            try:
                asset=load(rom,record,group,room,map_id,side)
                if asset['missing']:
                    raise ValueError('Unloaded BG tiles '+str(asset['missing']))
                data,sections,count,animation=pack_room(asset,placed.get((group,room),[]),record['warps'])
                (OUT/'packs'/f'{name}.RPK').write_bytes(data)
                render(asset).save(OUT/'reference'/f'{name}.png')
                render(asset,True).save(OUT/'uzebox'/f'{name}.png')
                track=music.get(asset['music'])
                row=dict(name=name,group=group,room=room,map_id=map_id,side_view=bool(side),
                    context_evidence=sorted(evidence),source_record=slot['record'],
                    tileset=asset['tileset'],animation_group=record['animation'],
                    background_patterns=count,animation=animation,placed_entities=placed.get((group,room),[]),
                    warps=record['warps'],music_id=asset['music'],music_bytes=track['bytes'] if track else 0,
                    pack_bytes=len(data),sections=sections,sha256=hashlib.sha256(data).hexdigest())
                if asset['startup_frames'] or asset['inherited_source']:
                    row['entry_setup']=dict(animation_frames=asset['startup_frames'],inherited_source=asset['inherited_source'])
                row['spi_bytes_with_default_music']=len(data)+row['music_bytes']
                row['spi_remaining_128k']=131072-row['spi_bytes_with_default_music']
                result.append(row)
            except Exception as exc:
                errors.append(dict(name=name,error=str(exc)))
            if limit and len(result)+len(errors)>=limit:
                break
        if limit and len(result)+len(errors)>=limit:
            break
        if (room&63)==63:
            print(f'{GROUPS[group]} {room:02X}: {len(result)} packs, {len(errors)} errors',flush=True)
    if previous:
        result=sorted(previous['rooms']+result,key=lambda r:(r['group'],r['room'],r['map_id'],r['side_view']))
    report=dict(version=1,rom_sha256=hashlib.sha256(rom).hexdigest(),rooms=result,
        unresolved_contexts=unresolved,errors=errors,
        scope='Initial pre-event geometry; normal entry with sword/shield, no followers. Initial sprite sheets, not simulated entity OAM. Non-static BG animation verified over 768 source frames. Context provenance distinguishes authored bindings from open-edge inference; entry_setup records retained tiles and startup settling.',
        summary=dict(packs=len(result),unresolved_contexts=len(unresolved),errors=len(errors),
                     total_pack_bytes=sum(r['pack_bytes'] for r in result)))
    (OUT/('partial.json' if limit else 'manifest.json')).write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report['summary']))
    if errors:
        print(json.dumps(errors[:15],indent=2))
    return report


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--limit',type=int)
    parser.add_argument('--repair',action='store_true',help='Retry only errors from the current manifest')
    args=parser.parse_args()
    export(args.limit,args.repair)
