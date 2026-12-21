"""Compile every dungeon context to fixed native records, without AVR assets.

Static pre-event rooms. Layout links preserve map identity; explicit warp
records retain side-view transitions. Keese and Tail Cave's Gels/hiding Zols
use original graphics and placements; unsupported entities stay reported.
"""
import json,re,shutil,textwrap
from pathlib import Path
from room_pack import read_pack,render_pack
from export_ladx import ROOT,SRC,dac,pack4
from ladx_rooms import assembly_bytes,section
import hud_assets

OUT=ROOT/'default/combat';ORACLE=ROOT/'default/dungeons'
META=12088
CARD_ENTITIES=13500
CARD_ATLAS=13568
OWL_ATLAS=15800
HARDHAT_ATLAS=CARD_ATLAS
PORTAL_ATLAS=17400
TAIL_DIALOG=16000
TAIL_DIALOG_STRIDE=160
OWL_ROOM_HINTS={0x03: "280", 0x04: "288", 0x0a: "280"}
MAPS=list(range(9))+[255]
NAMES=hud_assets.DUNGEON_NAMES

def clear_shutters(r,m):
    """First fully supported kill-room: original top/right shutter objects."""
    if m or r['room']!=0x12 or r['side_view']:return []
    return object_art(r, ((4,0x35),(5,0x36),(39,0x3b),(49,0x3c)))

def object_art(r, replacements):
    from compile_rooms import load
    from room_assets import pixels,orient,rgb555
    w=json.loads((ROOT/'default/world/manifest.json').read_text())
    record=next(s['record'] for s in w['slots'] if s['group']=='indoors_a' and s['index']==r['room'])
    a=load((ROOT/'assets/linksawakening.gbc').read_bytes(),w['rooms'][record],1,r['room'],0,0,equipped=False);g=a['g']
    colors=list(map(dac,rgb555(a['palettes'][:64])));result=[]
    for cell,obj in replacements:
        pos=cell//10*16+cell%10;dest=cell//10*64+cell%10*2
        g.write(0xd711+pos,obj);g.wram[2][0x711+pos]=obj;g.setpair(2,0xd711+pos);g.setpair(1,0x9800+dest);g.call(0x3018)
        tiles=[]
        for off in (0,1,32,33):
            tile=g.vram[0][0x1800+dest+off];attr=g.vram[1][0x1800+dest+off];at=0x1000+(tile if tile<128 else tile-256)*16
            tiles.append([colors[(attr&7)*4+c] for c in orient(pixels(g.vram[(attr>>3)&1][at:at+16]),attr)])
        result.append((cell,tiles))
    return result


def tail_objects(room, map_index, physical):
    """Authored Tail Cave objects that can change during play."""
    if map_index or room['side_view']:
        return []
    objects = {
        0x03: ((18, 0x0d, 0xbe), (29, 0x0b, 0x3b), (39, 0x0c, 0x3c),
               (29, 0x0b, 0x0b), (39, 0x0c, 0x0c)),
        0x04: ((74, 0x2f, 0x8c), (75, 0x30, 0x08),
               (32, 0xa7, 0x0f), (32, 0xa7, 0xa7),
               (20, 0x09, 0x39), (30, 0x0a, 0x3a),
               (20, 0x09, 0x09), (30, 0x0a, 0x0a)),
        0x07: ((4, 0x2d, 0x43), (5, 0x2e, 0x44)),
        0x08: ((14, 0xa0, 0xa1),),
        0x09: ((52, 0xde, 0x0d),),
        0x0a: ((28, 0x07, 0xa0), (28, 0x07, 0xa1),
               (38, 0x07, 0xa0), (38, 0x07, 0xa1)),
        0x0b: ((4, 0xa4, 0x43), (5, 0xa5, 0x44)),
        0x0d: ((64, 0xdd, 0x0d), (65, 0xdd, 0x0d)),
        0x0e: ((24, 0xa0, 0xa1),),
        0x0f: ((39, 0x33, 0x0b), (49, 0x34, 0x0c)),
        0x10: ((30, 0x31, 0x09), (40, 0x32, 0x0a)),
        0x11: ((4, 0x43, 0x35), (5, 0x44, 0x36),
               (30, 0x09, 0x39), (40, 0x0a, 0x3a),
               (4, 0x43, 0x43), (5, 0x44, 0x44),
               (30, 0x09, 0x09), (40, 0x0a, 0x0a)),
        0x13: ((28, 0x0d, 0xa0), (28, 0x0d, 0xa1)),
        0x1d: ((24, 0xa0, 0xa1),),
    }.get(room['room'], ())
    if room['room'] == 0x04:
        assert assembly_bytes(section('data/events/dungeons.asm','DungeonEventsTable'))[4] == 0x22
    for cell, closed, _ in objects:
        assert physical[cell] == closed, (room['name'], cell, physical[cell])
    return object_art(room, [(cell, opened) for cell, _, opened in objects]) if objects else []

def card_atlas(parts):
    from pack_sprites import encode, unpack
    from room_assets import rgb555

    obj = parts['sprites_4bpp']
    colors = list(map(dac, rgb555(parts['palettes_rgb555'][64:96])))
    frames = []
    suit_colors = []
    # ThreeOfAKindSpriteVariants uses these left tiles and CGB OBJ palettes.
    for tile, palette in ((0x74, 2), (0x70, 1), (0x78, 0), (0x7c, 3)):
        palette = colors[palette*4:palette*4+4]
        assert palette[1] == 0 and palette[3] == 175
        inks = (0, 5, 12 + len(suit_colors), 7)
        suit_colors.append(palette[2])
        halves = [unpack(obj[t*32:(t+2)*32]) for t in (tile, tile+2)]
        assert all(any(half) for half in halves)
        for xs in (range(16), range(15, -1, -1)):
            frames.append(pack4([inks[halves[x//8][y*8+x%8]] for y in range(16) for x in xs]))
    atlas, _, _ = encode(frames, CARD_ATLAS)
    assert CARD_ATLAS + len(atlas) <= OWL_ATLAS
    return atlas, suit_colors


def hardhat_atlas(parts):
    from pack_sprites import encode, unpack
    from room_assets import rgb555

    colors = list(map(dac, rgb555(parts['palettes_rgb555'][72:80])))
    assert colors[1:] == [0, 31, 175]
    obj = parts['sprites_4bpp']
    frames = []
    for tile in (0x44, 0x46):
        half = unpack(obj[tile*32:(tile+2)*32])
        assert any(half)
        frames.append(pack4([(0,5,13,7)[half[y*8+min(x,15-x)]] for y in range(16) for x in range(16)]))
    atlas, _, _ = encode(frames, HARDHAT_ATLAS)
    assert HARDHAT_ATLAS + len(atlas) <= OWL_ATLAS
    return atlas


def spiked_atlas(parts):
    from pack_sprites import encode, unpack

    obj = parts['sprites_4bpp']
    frames = []
    for tile in (0x70, 0x72, 0x74, 0x76):
        half = unpack(obj[tile*32:(tile+2)*32])
        assert any(half)
        frames.append(pack4([(0,5,6,7)[half[y*8+min(x,15-x)]] for y in range(16) for x in range(16)]))
    atlas, _, _ = encode(frames, CARD_ATLAS)
    assert CARD_ATLAS + len(atlas) <= OWL_ATLAS
    return atlas


def goomba_atlas(parts):
    from pack_sprites import encode, unpack
    from room_assets import rgb555

    colors = list(map(dac, rgb555(parts['palettes_rgb555'][80:88])))
    assert colors[1:] == [0,7,175]
    obj = parts['sprites_4bpp']
    halves = [unpack(obj[tile*32:(tile+2)*32]) for tile in (0x4a,0x4c)]
    assert all(any(half) for half in halves)
    pixels = [halves[x//8][y*8+x%8] for y in range(16) for x in range(16)]
    frames = [pack4([(0,5,12,7)[pixels[y*16+x]] for y in range(16) for x in xs])
              for xs in (range(16),range(15,-1,-1))]
    atlas, _, _ = encode(frames, CARD_ATLAS)
    assert CARD_ATLAS+len(atlas) <= OWL_ATLAS
    return atlas


def trap_atlas(parts):
    from pack_sprites import encode, unpack
    from room_assets import rgb555

    sheet = parts['sprites_4bpp'][0x50*32:0x52*32]
    canonical = read_pack((ROOT/'default/rooms/packs/1_0B_00_0.RPK').read_bytes())['parts']['sprites_4bpp'][0x50*32:0x52*32]
    # The Feather room inherits its sprites from the preceding corridor.
    assert not any(sheet) or sheet == canonical
    obj = unpack(canonical)
    assert any(obj)
    colors = list(map(dac, rgb555(parts['palettes_rgb555'][80:88])))
    frame = pack4([(0,5,12,7)[obj[y*8+min(x,15-x)]]
                   for y in range(16) for x in range(16)])
    atlas, _, _ = encode([frame], PORTAL_ATLAS)
    return atlas, colors[1:]


def rolling_atlas(parts):
    from pack_sprites import encode, unpack
    from room_assets import rgb555

    obj = parts['sprites_4bpp']
    colors = list(map(dac,rgb555(parts['palettes_rgb555'][64:128])))
    assert colors[25:28] == [229,139,0] and colors[29:32] == [156,74,0]
    source = assembly_bytes(section('code/entities/06_rolling_bones.asm','Data_006_6E1E'))
    assert len(source) == 96
    frames = []
    # Split the three bottom OAM pieces into a 16x16 part and an 8x16 part.
    for pose in (0,1,3,4):
        body = [0]*384
        for q in range(3):
            _,_,tile,flags = source[pose*16+q*4:pose*16+q*4+4]
            half = unpack(obj[tile*32:(tile+2)*32])
            assert any(half)
            for y in range(16):
                for x in range(8):
                    c = half[y*8+(7-x if flags&32 else x)]
                    body[y*24+q*8+x] = (0,12,13,5)[c]
        frames.append(pack4([body[y*24+x] for y in range(16) for x in range(16)]))
        frames.append(pack4([body[y*24+16+x] if x<8 else 0 for y in range(16) for x in range(16)]))
    head = unpack(obj[0x6e*32:0x70*32])
    assert any(head)
    for flip in (False,True):
        frames.append(pack4([(0,12,13,5)[head[y*8+(7-x if flip else x)]] if x<8 else 0
                             for y in range(16) for x in range(16)]))
    bar = unpack(obj[0x6c*32:0x6e*32])
    assert any(bar)
    for flip in (False,True):
        frames.append(pack4([(0,14,15,5)[bar[(15-y if flip else y)*8+min(x,15-x)]]
                             for y in range(16) for x in range(16)]))
    atlas, _, _ = encode(frames,CARD_ATLAS)
    assert CARD_ATLAS+len(atlas)<=PORTAL_ATLAS
    return atlas


def rolling_bar_image(raw,parts):
    from pack_sprites import unpack

    floor = [unpack(raw[(r*20+c)*32:(r*20+c+1)*32]) for r in (2,3) for c in (2,3)]
    # The fight's bar stays over this repeating 16x16 interior floor.
    for r in range(2,14):
        for c in range(2,18):
            at=(r*20+c)*32
            assert unpack(raw[at:at+32]) == floor[(r&1)*2+(c&1)]
    half = unpack(parts['sprites_4bpp'][0x6c*32:0x6e*32])
    images = bytearray()
    for parity in range(2):
        for offset in range(8):
            for pose in range(2):
                image = []
                for y in range(16):
                    for x in range(24):
                        sx=(x+parity*8)&15
                        color=floor[(y>>3)*2+(sx>>3)][(y&7)*8+(sx&7)]
                        if offset<=x<offset+16:
                            bx=x-offset
                            c=half[(15-y if pose else y)*8+min(bx,15-bx)]
                            if c:color=(0,14,15,5)[c]
                        image.append(color)
                for ty in range(2):
                    for tx in range(3):
                        images.extend(pack4([image[(ty*8+y)*24+tx*8+x] for y in range(8) for x in range(8)]))
    images.extend(b''.join(pack4(tile) for tile in floor))
    assert len(images)==6272
    return images


def portal_atlas(parts):
    from pack_sprites import encode,unpack
    half = unpack(parts['sprites_4bpp'][0x1e*32:0x20*32])
    assert any(half)
    frames = []
    for pose in range(2):
        frames.append(pack4([(0,5,14,7)[half[(15-y if bool(pose) != (x>=8) else y)*8+min(x,15-x)]]
                             for y in range(16) for x in range(16)]))
    atlas, _, _ = encode(frames,PORTAL_ATLAS)
    assert PORTAL_ATLAS+len(atlas)<=18552
    return atlas


def tail_dialogue(filename, label):
    text = (SRC/f'text/{filename}').read_text().split(f'Dialog{label}::', 1)[1]
    text = re.search(r'dialog_text "([^"]+)"', text)[1]
    source = (SRC/'data/codepoint_to_tile.asm').read_text()
    mapping = assembly_bytes(re.sub(r'(?<![\w$])0(?!\w)', '$00', source))
    rows = textwrap.wrap(text, 16)
    if len(rows) % 2:
        rows.append('')
    data = bytes([len(rows)//2, *(mapping[ord(c)] for row in rows for c in row.ljust(16))])
    assert len(data) <= TAIL_DIALOG_STRIDE
    return data


def main():
    ORACLE.mkdir(exist_ok=True)
    source=json.loads((ROOT/'default/rooms/manifest.json').read_text())['rooms']
    contexts=[sorted([r for r in source if r['group'] and r['map_id']==m],key=lambda r:(r['room'],r['side_view'])) for m in MAPS]
    lookup={(r['map_id'],r['room'],bool(r['side_view'])):(m,i) for m,rs in enumerate(contexts) for i,r in enumerate(rs)}
    # The original Manbo teleport table names actual dungeon entrances;
    # instrument rooms also contain outdoor returns and must not be chosen.
    entry_data=assembly_bytes(section('code/bank14.asm','Data_014_4DF1'))[:45]+assembly_bytes(section('code/bank14.asm','Data_014_4E3C'))[:5]
    entry_warps=[list(entry_data[i:i+5]) for i in range(0,50,5)]
    entry_indices=[lookup[(w[1],w[2],False)][1] for w in entry_warps]
    event_entrances={}
    for w,index,rs in zip(entry_warps,entry_indices,contexts):
        back=next(b for b in rs[index]['warps'] if b[0]&3==0)
        event_entrances.setdefault(back[2],[]).append(w)
    template=(OUT/'BEDROOM.DAT').read_bytes();entities=int(re.search(r'OPENING_ENTITIES (\d+)',(OUT/'opening.h').read_text())[1])
    # Tileset FF rooms inherit sprite sheets from neighboring rooms. Resolve
    # the shared dungeon Keese sheet once instead of exporting their blank VRAM.
    keese_obj=read_pack((ROOT/'default/rooms/packs/1_07_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
    # Tail Cave slimes share the existing atlas's original 52/54/56 sheet.
    # Room 05 inherits this sheet; its initial snapshot contains blank tiles.
    slime_obj=read_pack((ROOT/'default/rooms/packs/1_13_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
    atlas_slimes=read_pack((ROOT/'default/rooms/packs/0_71_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
    assert slime_obj[0x52*32:0x58*32]==atlas_slimes[0x52*32:0x58*32]
    extra=int(re.search(r'OPENING_EXTRA (\d+)',(OUT/'opening.h').read_text())[1])
    physics=[assembly_bytes(section('data/objects/physics.asm',n)) for n in ('Indoors1ObjectPhysicFlags','Indoors2ObjectPhysicFlags')]
    layouts={}
    text=(SRC/'data/maps/layouts.asm').read_text()
    for m in range(10):
        block=text.split(f'MapLayout{11 if m==9 else m}::')[1].split('\nMapLayout')[0]
        grid=[]
        for line in block.splitlines():
            line=line.split(';')[0]
            if 'db ' in line:grid.extend(int(t.strip().replace('$','0x'),0) for t in line.split('db',1)[1].split(','))
        assert len(grid)==64
        layouts[m]=grid
    unresolved=[];reports=[];starts=[];music_fallbacks=[]
    tail_rooms=[]
    def target(w):
        cat,mid,room,x,y=w
        if cat&3==0:return (255,room,max(0,min(144,x-8)),max(0,min(112,y-16)))
        found=lookup.get((mid,room,(cat&3)==2))
        if found is None:return None
        return (*found,max(0,min(144,x-8)),max(0,min(112,y-16)))
    def metadata(r,p,m):
        grid=layouts[m];raw=r['room'];neighbors=[255]*4
        # Color boss room 00 has a single authored position despite filler 00.
        pos=25 if m==9 and raw==0 else next((i for i,v in enumerate(grid) if v==raw and v),None)
        if pos is not None:
            for d,step in enumerate((8,-8,-1,1)):
                q=pos+step
                if not 0<=q<64 or d>=2 and q//8!=pos//8:continue
                n=grid[q]
                if not n and not(m==9 and q==25):continue
                v=lookup.get((r['map_id'],n,False))
                if v:neighbors[d]=v[1]
        if m == 0 and r['side_view'] and raw in (0x18,0x19,0x1a,0x1b):
            # Side-view pairs have their own horizontal layout, separate from
            # the overhead grid. Only authored ladders connect them upstairs.
            neighbors=[255]*4
            partner=raw^1
            neighbors[3 if not(raw&1) else 2] = lookup[(0,partner,True)][1]
        warps=[]
        # Indoor stair objects use the first warp in the original engine.
        # Multiple side-view exits are paired by position (left then right).
        places=[(i%10*16,i//10*16,o) for i,o in enumerate(p['parts']['physical']) if o in (0xbe,0xbf,0xcb,0xc5,0xc6,0xf9)]
        if m == 0 and raw == 3 and not r['side_view']:
            # BF is a hidden stair marker. Its reveal event supplies BE.
            assert len(r['warps']) == 1 and r['warps'][0][2] == 0x19
            places = [(128, 16, 0xbe)]
        if r['side_view']:
            ladders=[(i%10*16,i//10*16,o) for i,o in enumerate(p['parts']['physical']) if o in (0x62,0x63,0x67) and i//10<2]
            places=sorted({x: (x,y,o) for x,y,o in reversed(ladders)}.values())
        for j,w in enumerate(r['warps']):
            dest=target(w)
            if dest is None:unresolved.append(dict(source=r['name'],warp=w));continue
            if m==0 and raw==2 and not r['side_view']:
                # The instrument's overworld warp is driven by its pickup script.
                # Ordinary room-edge travel still returns to the boss chamber.
                assert w[0]&3==0
                x,y,kind=72,112,4
            elif m==0 and raw==6 and not r['side_view']:
                assert w==[0xe2,0,0x1a,0x28,0x13]
                x,y,kind=0,0,3
            elif places:
                x,y,o=places[min(j,len(places)-1)];kind=1
            elif w[0]&3==0:x,y,kind=72,112,2
            else:
                unresolved.append(dict(source=r['name'],warp=w,reason='No static stair trigger'));continue
            warps.extend((x,y,kind,*dest,0))
        assert len(warps)<=4*8
        return bytes([0x44,0x47,int(r['side_view']),len(warps)//8]+neighbors+warps)
    for m,rs in enumerate(contexts):
        assert 0<len(rs)<240
        records=[]
        for i,r in enumerate(rs):
            p=read_pack((ROOT/'default/rooms/packs'/f"{r['name']}.RPK").read_bytes())
            im=render_pack(p);cells=[[dac(c) for c in im.crop((x,y,x+8,y+8)).getdata()] for y in range(0,128,8) for x in range(0,160,8)]
            shutters=clear_shutters(r,m)
            tail_patches=tail_objects(r,m,p['parts']['physical'])
            if tail_patches:
                tail_rooms.append(i)
            assert not (shutters and tail_patches)
            groups=[]
            for v in sorted(cells+[v for cell,tiles in shutters for v in tiles]+[v for cell,tiles in tail_patches for v in tiles],key=lambda v:-len(set(v))):
                c=set(v)
                if any(c<=g for g in groups):continue
                candidates=[g for g in groups if len(g|c)<=8]
                if candidates:min(candidates,key=lambda g:len(c-g)).update(c)
                else:groups.append(c)
            assert len(groups)<=7,(r['name'],len(groups))
            raw=bytearray(template);attrs=[];pal=bytearray(template[11960:12088]);usable=[0,1,2,3,8,9,10,11]
            for gidx,g in enumerate(groups):
                for c,value in zip(usable,sorted(g)+[0]*8):pal[gidx*16+c]=value
            def encode_tile(colors):
                group=next(k for k,g in enumerate(groups) if set(colors)<=g)
                inks=[next(k for k in usable if pal[group*16+k]==c) for c in colors]
                return group,pack4(inks)
            for cell,v in enumerate(cells):
                group,packed=encode_tile(v)
                attrs.append(group)
                raw[cell*32:cell*32+32]=packed
            raw[11520:11840]=bytes(attrs)
            ph=physics[int(r['group']==2)]
            raw[11880:11960]=bytes(ph[o] for o in p['parts']['physical'])
            raw[11960:12088]=pal
            raw[entities:entities+13]=bytes(13);raw[entities+13:entities+23]=bytes(10)
            placed=[e for e in r['placed_entities'] if (e['id']==25 or m==0 and e['id'] in (28,39,155)) and not r['side_view']]
            assert len(placed)<=6,(r['name'],len(placed))
            raw[entities:entities+1+len(placed)*3]=bytes([len(placed)])+bytes(v for e in placed for v in (e['x']*16,e['y']*16,e['id']))
            slimes=[e for e in placed if e['id'] in (28,155)]
            if slimes:
                sheet=p['parts']['sprites_4bpp'][0x52*32:0x58*32]
                assert not any(sheet) or sheet==slime_obj[0x52*32:0x58*32],r['name']
                from room_assets import rgb555
                colors=[dac(c) for c in rgb555(p['parts']['palettes_rgb555'][64:128])]
                # Hiding Zols use OBJ palette 0, already shared with Link.
                assert all(raw[11960+g*16+c+4]==colors[c] for g in range(8) for c in (1,2,3)),r['name']
                if any(e['id']==28 for e in slimes):
                    # Gel's existing centered frames use inks 12/4/15. These
                    # slots do not overlap Link's 5/6/7 or background inks.
                    for g in range(8):
                        for ink,c in zip((12,4,15),colors[9:12]):raw[11960+g*16+ink]=c
            if any(e['id']==25 for e in placed):
                # Original dungeon handler uses tiles 42/40 and mirrors the
                # right half; cave B uses different 62/60 graphics. Palette 0
                # is shared with Link, so retain the compositor's 4..7 colors.
                obj=keese_obj
                for frame,tile in enumerate((0x42,0x40)):
                    v=[c for b in obj[tile*32:(tile+2)*32] for c in (b>>4,b&15)]
                    graphic=pack4([c+4 if (c:=v[y*8+(x if x<8 else 15-x)]) else 0 for y in range(16) for x in range(16)])
                    assert any(graphic),(r['name'],tile,'Missing Keese sheet')
                    at=extra+(67-48+frame)*128;raw[at:at+128]=graphic
            raw[META:12408]=bytes(12408-META)
            meta=metadata(r,p,m);raw[META:META+len(meta)]=meta
            if shutters:
                assert assembly_bytes(section('data/events/dungeons.asm','DungeonEventsTable'))[0x12]==0x21
                assert len(placed)==4 and all(e['id']==25 for e in placed)
                patch=bytearray()
                for opened in (False,True):
                    for cell,tiles in shutters:
                        first=cell//10*40+cell%10*2
                        for q in range(4):
                            patch_cell=first+(q>>1)*20+(q&1)
                            if opened:patch+=bytes([raw[11520+patch_cell]])+raw[patch_cell*32:(patch_cell+1)*32]
                            else:
                                group,packed=encode_tile(tiles[q])
                                patch+=bytes([group])+packed
                assert len(patch)==1056;raw[12408:12408+len(patch)]=patch
            if tail_patches:
                # Four tile records per changed 16x16 object, as used by shutters.
                patch=bytearray()
                for _,tiles in tail_patches:
                    for colors in tiles:
                        group,packed=encode_tile(colors)
                        patch+=bytes([group])+packed
                assert 12408+len(patch) <= CARD_ENTITIES
                raw[12408:12408+len(patch)]=patch
            card_entities = []
            raw[CARD_ENTITIES+10] = 0
            if any(e['id']==39 for e in placed):
                atlas, colors = trap_atlas(p['parts'])
                assert colors[0] == 0 and colors[2] == 175, (r['name'], colors)
                raw[PORTAL_ATLAS:PORTAL_ATLAS+len(atlas)] = atlas
                for g in range(8):
                    raw[11960+g*16+12] = colors[1]
            if m == 0 and r['room'] in (0x08,0x0b):
                path, label = ('dialog_2.asm','0A9') if r['room']==0x08 else ('dialog_1.asm','000')
                dialogue = tail_dialogue(path,label)
                raw[TAIL_DIALOG:TAIL_DIALOG+len(dialogue)] = dialogue
            if m == 0 and r['room'] == 0x0a:
                card_entities = [e for e in r['placed_entities'] if e['id'] == 144]
                assert len(card_entities) == 3
                raw[CARD_ENTITIES:CARD_ENTITIES+9] = bytes(
                    v for e in card_entities for v in (e['x']*16, e['y']*16, e['id']))
                atlas, colors = card_atlas(p['parts'])
                raw[CARD_ATLAS:CARD_ATLAS+len(atlas)] = atlas
                for g in range(8):
                    raw[11960+g*16+12:11960+g*16+16] = bytes(colors)
                dialogue = tail_dialogue('dialog_2.asm', '0A8')
                raw[TAIL_DIALOG:TAIL_DIALOG+len(dialogue)] = dialogue
            if m == 0 and r['room'] in (0x11,0x17) and not r['side_view']:
                portal = portal_atlas(p['parts'])
                raw[PORTAL_ATLAS:PORTAL_ATLAS+len(portal)] = portal
                if r['room']==0x11:
                    assert assembly_bytes(section('data/events/dungeons.asm','DungeonEventsTable'))[0x11] == 0xc1
                    card_entities = [e for e in r['placed_entities'] if e['id'] in (129,130)]
                    assert [e['id'] for e in card_entities] == [129,130]
                    raw[CARD_ENTITIES:CARD_ENTITIES+6] = bytes(
                        value for e in card_entities for value in (e['x']*16,e['y']*16,e['id']))
                    (OUT/'ROLLBAR.DAT').write_bytes(rolling_bar_image(raw,p['parts']))
                    atlas = rolling_atlas(p['parts'])
                    raw[CARD_ATLAS:CARD_ATLAS+len(atlas)] = atlas
                    for g in range(8):
                        raw[11960+g*16+12:11960+g*16+16] = bytes([229,139,156,74])
            if m == 0 and r['room'] == 0x13:
                beetle = next(e for e in r['placed_entities'] if e['id'] == 32)
                card_entities = [beetle]
                raw[CARD_ENTITIES:CARD_ENTITIES+3] = bytes((beetle['x']*16, beetle['y']*16, beetle['id']))
                atlas = hardhat_atlas(p['parts'])
                raw[HARDHAT_ATLAS:HARDHAT_ATLAS+len(atlas)] = atlas
                for g in range(8):
                    raw[11960+g*16+13] = 31
            if m == 0 and r['side_view'] and r['room'] in (0x18,0x19):
                card_entities = [e for e in r['placed_entities'] if e['id']==159]
                assert len(card_entities) == (1 if r['room']==0x18 else 2)
                raw[CARD_ENTITIES:CARD_ENTITIES+3*len(card_entities)] = bytes(
                    value for e in card_entities for value in (e['x']*16,e['y']*16,e['id']))
                raw[CARD_ENTITIES+10] = len(card_entities)
                atlas = goomba_atlas(p['parts'])
                raw[CARD_ATLAS:CARD_ATLAS+len(atlas)] = atlas
                for g in range(8):
                    raw[11960+g*16+12] = 7
            if m == 0 and r['room'] == 3:
                assert assembly_bytes(section('data/events/dungeons.asm','DungeonEventsTable'))[3] == 0xa1
                card_entities = [e for e in r['placed_entities'] if e['id'] == 44]
                assert len(card_entities) == 2
                raw[CARD_ENTITIES:CARD_ENTITIES+6] = bytes(
                    value for e in card_entities for value in (e['x']*16, e['y']*16, e['id']))
                atlas = spiked_atlas(p['parts'])
                raw[CARD_ATLAS:CARD_ATLAS+len(atlas)] = atlas
            if m == 0 and r['room'] == 0x1d:
                dialogue = tail_dialogue('dialog_1.asm', '097')
                raw[TAIL_DIALOG:TAIL_DIALOG+len(dialogue)] = dialogue
            if m == 0 and r['room'] in OWL_ROOM_HINTS:
                from pack_sprites import encode, unpack
                owl = next(e for e in r['placed_entities'] if e['id'] == 66)
                assert owl['y'] == 0
                raw[CARD_ENTITIES+9] = owl['x']*16
                obj = unpack(p['parts']['sprites_4bpp'][0x5e*32:0x60*32])
                assert any(obj)
                frame = pack4([(0,5,13,7)[obj[y*8+min(x,15-x)]] for y in range(16) for x in range(16)])
                atlas, _, _ = encode([frame], OWL_ATLAS)
                assert OWL_ATLAS + len(atlas) <= TAIL_DIALOG
                raw[OWL_ATLAS:OWL_ATLAS+len(atlas)] = atlas
                for g in range(8):
                    raw[11960+g*16+13] = 31
                for record, (path, label) in enumerate((('dialog_3.asm', '110'), ('dialog_dx.asm', OWL_ROOM_HINTS[r['room']])), 1):
                    dialogue = tail_dialogue(path, label)
                    at = TAIL_DIALOG+record*TAIL_DIALOG_STRIDE
                    raw[at:at+len(dialogue)] = dialogue
            else:
                raw[CARD_ENTITIES+9] = 0
            (ORACLE/f'D{m:02X}-{i:02X}.bin').write_bytes(raw);records.append(raw)
            if i==0:im.resize((480,384)).save(ORACLE/f'D{m:02X}.png')
            reports.append(dict(map=m,index=i,name=r['name'],raw_room=r['room'],side_view=r['side_view'],neighbors=list(meta[4:8]),warps=[list(meta[k:k+8]) for k in range(8,len(meta),8)],entities=placed,tail_puzzle_entities=card_entities,unsupported_entities=[e for e in r['placed_entities'] if e not in placed and e not in card_entities and not (m==0 and r['room'] in (0x11,0x17) and e['id']==97)]))
        (OUT/f'D{m:02X}.DAT').write_bytes(b''.join(records))
        # Select the actual entrance room (outdoor return warp), not the boss.
        start=entry_indices[m];starts.append(start)
        track=rs[start]['music_id'];music=ROOT/f'default/music/{track:02X}.GBR'
        shutil.copy2(music,OUT/f'D{m:02X}.GBR')
        print(NAMES[m],len(rs),'rooms; entry',start,'music',track,flush=True)
    # Attach supported outdoor dungeon entrances; existing authored interiors
    # keep their IDs and trigger code. Derive threshold from return coordinates.
    entrances=[]
    for room in range(256):
        r=next(r for r in source if r['group']==0 and r['room']==room)
        p=read_pack((ROOT/f'default/rooms/packs/{r["name"]}.RPK').read_bytes())
        warps=[]
        source_warps=list(r['warps'])
        for w in event_entrances.get(room,[]):
            if not any((v[0]&3,v[1],v[2])==(w[0]&3,w[1],w[2]) for v in source_warps):source_warps.append(w)
        for w in source_warps:
            dest=target(w)
            if dest is None or dest[0]==255:continue
            tr=contexts[dest[0]][dest[1]]
            back=next((b for b in tr['warps'] if b[0]&3==0 and b[2]==room),None)
            if back is None:unresolved.append(dict(source=r['name'],warp=w,reason='No return threshold'));continue
            rx,ry=back[3]-8,back[4]-16
            choices=[(i%10*16,i//10*16,o) for i,o in enumerate(p['parts']['physical']) if o in (0x61,0xc2,0xc5,0xc6,0xcb,0xe1,0xe2,0xe3,0xba)]
            if not choices:
                # Event-created entrances (waterfall/tower) still have an
                # authored return coordinate. Exploration exposes that point.
                x,y,o=max(0,min(144,rx)),max(0,min(112,ry)),0xc6
            else:x,y,o=min(choices,key=lambda q:abs(q[0]-rx)+abs(q[1]-ry))
            if abs(x-rx)>16 or abs(y-ry)>32:unresolved.append(dict(source=r['name'],warp=w,reason='Distant threshold'));continue
            kind=int(o in (0x61,0xc5,0xc6));entry=(x,y,kind,*dest,0)
            if tuple(entry) not in [tuple(warps[i:i+8]) for i in range(0,len(warps),8)]:
                warps.extend(entry);entrances.append(dict(room=room,x=x,y=y,target=list(dest)))
        raw=bytearray((OUT/f'R{room:02X}.DAT').read_bytes());raw[META:12408]=bytes(12408-META)
        assert len(warps)<=32
        meta=bytes([0x44,0x47,0,len(warps)//8]+[255]*4+warps);raw[META:META+len(meta)]=meta
        (OUT/f'R{room:02X}.DAT').write_bytes(raw)
    missing=set(enumerate(entry_indices))-{tuple(e['target'][:2]) for e in entrances}
    assert not missing,('Missing canonical dungeon entrances',missing)
    header='#define DUNGEON_META 12088U\n#define DUNGEON_COUNT 10\n'
    header+='#define DUNGEON_CLEAR_ROOM 17\n#define DUNGEON_CLEAR_PATCH 12408U\nstatic const u8 dungeon_shutters[] PROGMEM={4,5,39,49};\n'
    chest_table=(SRC/'data/chests/indoors_a.asm').read_text()
    rewards=re.findall(r'^\s*db\s+(\w+)',chest_table,re.M)
    assert rewards[0x0e]=='CHEST_SMALL_KEY'
    assert rewards[0x0a]=='CHEST_STONE_BEAK'
    assert rewards[0x13]=='CHEST_SMALL_KEY'
    assert rewards[0x1d]=='CHEST_FEATHER'
    assert rewards[0x08]=='CHEST_NIGHTMARE_KEY'
    assert len(tail_rooms)==14
    assert TAIL_DIALOG + 3*TAIL_DIALOG_STRIDE <= entities
    header+=f'#define TAIL_CARD_ENTITIES {CARD_ENTITIES}U\n#define TAIL_CARD_ATLAS {CARD_ATLAS}U\n#define TAIL_DIALOG {TAIL_DIALOG}U\n'
    header+='#define TAIL_BAR_BASE 0xa000U\n#define TAIL_BAR_BYTES 6272U\n'
    header+=f'#define TAIL_PORTAL_ATLAS {PORTAL_ATLAS}U\n#define TAIL_ENTRY_ROOM {entry_indices[0]}\n'
    header+=f'#define TAIL_OWL_ATLAS {OWL_ATLAS}U\n#define TAIL_HARDHAT_ATLAS {HARDHAT_ATLAS}U\n#define TAIL_DIALOG_STRIDE {TAIL_DIALOG_STRIDE}U\n'
    fine_source = section('code/entities/bank3.asm','FineCollisionShapes')
    fine = assembly_bytes(re.sub(r'(?<![\w$])([01])(?!\w)',r'$0\1',fine_source))
    assert len(fine) == 72 and set(fine) == {0,1}
    masks = [sum(fine[16+i*4+q]<<q for q in range(4)) for i in range(14)]
    header+='static const u8 dungeon_fine_collision[] PROGMEM={'+','.join(map(str,masks))+'};\n'
    for name,index in zip(('SPIKED','KEY_UPPER','KEY_LOWER','NIGHTMARE','KEY_ROUTE','CARD','BOSS_DOOR','CRYSTAL','KEY_CHEST','KEY_EAST','KEY_WEST','ROLLING','HARDHAT','FEATHER'),tail_rooms):
        header+=f'#define TAIL_{name}_ROOM {index}\n'
    header+='static const u8 dungeon_counts[] PROGMEM={'+','.join(str(len(r)) for r in contexts)+'};\n'
    offsets=[];at=0
    for rs in contexts:offsets.append(at);at+=len(rs)*6
    assert 0x1000+at<=0x1900,'Dungeon indexes overlap SFX'
    header+='static const u16 dungeon_offsets[] PROGMEM={'+','.join(map(str,offsets))+'};\n'
    header+='static const u8 dungeon_starts[] PROGMEM={'+','.join(map(str,starts))+'};\n'
    header+='static const u8 dungeon_spawn[][2] PROGMEM={'+','.join('{'+f'{w[3]-8},{w[4]-16}'+'}' for w in entry_warps)+'};\n'
    (OUT/'dungeons.h').write_text(header)
    (OUT/'dungeons.json').write_text(json.dumps(dict(rooms=reports,entrances=entrances,unresolved=unresolved,total=len(reports),names=NAMES,music_fallbacks=music_fallbacks),indent=2))
    print('Dungeon contexts:',len(reports),'outdoor entrances:',len(entrances),'unresolved triggers:',len(unresolved))

if __name__=='__main__':main()
