"""Export the decoded first-level NES nametables to a 128 KiB SPI image.

Includes baseline tiles, collision, occupancy, and native prototype actor records.
The four captured nametables are arranged as a 512 by 480 pixel world.
"""
from pathlib import Path
import hashlib
import json
import struct
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'default'
WIDTH, HEIGHT, STRIDE, PANORAMA = 512, 480, 134, 16384
# FCEUX default palette components for this scene (six-bit values scaled by 4).
# https://github.com/TASEmulators/fceux/blob/master/src/palettes/palettes.h
# Six-bit components from the FCEUX default palette; retain the original
# fixture's x4 conversion so existing level-one DAC quantization stays stable.
PALETTE_HEX = """
1d1d1d 090623 00002a 110027 23001d 2a0004 290000 1f0200
100b00 001100 001400 000f05 060f17 000000 000000 000000
2f2f2f 001c3b 080e3b 20003c 2f002f 390016 360a00 321303
221c00 002500 002a00 00240e 002022 000000 000000 000000
3f3f3f 0f2f3f 17253f 33223f 3d1e3f 3f1d2d 3f1d18 3f260e
3c2f0f 203404 133712 163e26 003a36 1e1e1e 000000 000000
3f3f3f 2a393f 31353f 35323f 3f313f 3f3136 3f2f2c 3f362a
3f3928 383f28 2a3c2f 2c3f33 273f3c 313131 000000 000000
"""
RGB = {i:tuple(v*4 for v in bytes.fromhex(c)) for i,c in enumerate(PALETTE_HEX.split())}

def export_level(source=ROOT/'build/levels/000', level=0, quiet=False):
    OUT.mkdir(exist_ok=True)
    rom = (ROOT/'assets/Gauntlet (USA).nes').read_bytes()
    if rom[:8] != bytes.fromhex('4e45531a08084900') or len(rom)!=196624:
        raise ValueError('Expected the supplied US Gauntlet iNES image')
    cpu=source.with_suffix('.cpu').read_bytes()
    ppu = bytearray(source.with_suffix('.ppu').read_bytes())
    # Loader capture precedes the first gameplay NMI: install the selected
    # monster CHR banks instead of retaining the menu's banks 35/27.
    chr_rom=rom[16+131072:]
    for page,bank in ((6,cpu[0x0b]),(7,cpu[0x0c])):
        ppu[page*1024:(page+1)*1024]=chr_rom[bank*1024:(bank+1)*1024]
    if len(ppu)!=16384:
        raise ValueError('First-level PPU capture is missing or unexpected')
    codec=json.loads((ROOT/'tools/codec.json').read_text())
    # Universal background color overrides each local palette's zero entry.
    nes_colors=[ppu[0x3f00+(i if i%4 else 0)] & 63 for i in range(16)]
    colors=[RGB[c] for c in nes_colors]
    dac=[round(r*7/255)|(round(g*7/255)<<3)|(round(b*3/255)<<6) for r,g,b in colors]
    tiles=bytearray()
    for tile in range(256):
        for y in range(8):
            lo,hi=ppu[0x1000+tile*16+y],ppu[0x1008+tile*16+y]
            pixels=[((lo>>(7-x))&1)|(((hi>>(7-x))&1)<<1) for x in range(8)]
            for x in (0,4):
                tiles.append(sum(pixels[x+j]<<(6-2*j) for j in range(4)))
    refs,attrs=bytearray(),bytearray()
    for ty in range(60):
        for tx in range(64):
            nt=(ty//30)*2+tx//32; x,y=tx%32,ty%30
            base=0x2000+nt*1024
            refs.append(ppu[base+y*32+x])
            attr=ppu[base+960+(y//4)*8+x//4]
            attrs.append((attr>>((y%4//2)*4+(x%4//2)*2))&3)
    # The loader snapshot can catch blinking floor objects in their blank
    # phase. Give their static native representation the visible NES frame.
    for slot in range(2,128):
        kind=cpu[0x400+slot]
        if kind in (0x15,0x16,0x17):
            # Unsupported actors remain static, but may have been represented
            # by OAM only at capture time. Stamp their real resting artwork.
            index=cpu[0xbf92+(kind-0x12)*6+cpu[0xb]//2]
            if not index:
                index=cpu[0xbf92+(kind-0x12)*6+cpu[0xc]//2]
                if index:index+=16
            if not index:continue
        elif kind in (1,10,11,12,0x48):index=cpu[0xbb90+kind]
        else:continue
        x=cpu[0x480+slot]//4;y=cpu[0x500+slot]//4
        for dx,dy,address in ((0,0,0xb54e),(1,0,0xb62b),(0,1,0xb708),(1,1,0xb7e5)):
            refs[(y+dy)*64+x+dx]=cpu[address+index]
            attrs[(y+dy)*64+x+dx]=cpu[0xb942+index]&3
    original_tiles=bytes(tiles)
    from level_dragon_art import bake
    dragon_art=None # Heads are composed from original sprite frames at runtime.
    from level_death_art import bake as bake_death, TileBudgetError
    original_art=(refs[:],attrs[:],tiles[:])
    for reserve_marker in (True,False):
        refs[:],attrs[:],tiles[:]=original_art
        try:
            death_art=bake_death(cpu,ppu,refs,attrs,tiles,RGB,reserve_marker=reserve_marker)
            slime_art=bytes(45) # Live sprite art retains green independently of the room palettes.
            break
        except TileBudgetError:
            if not reserve_marker:raise
    panorama=bytearray(STRIDE*HEIGHT)
    expected=bytearray(WIDTH*HEIGHT)
    for ty in range(60):
        for tx in range(64):
            cell=ty*64+tx;tile=refs[cell];pal=attrs[cell]
            for y in range(8):
                for half in range(2):
                    v=tiles[tile*16+y*2+half]
                    panorama[(ty*8+y)*STRIDE+tx*2+half]=codec['s240_bg_encode'][v]
                    for x in range(4):
                        expected[(ty*8+y)*WIDTH+tx*8+half*4+x]=dac[pal*4+((v>>(6-2*x))&3)]
    # Six lookahead bytes let the raster finish the right edge while seeking
    # back to this row's left edge. These are pixels, not blank padding.
    for y in range(HEIGHT):
        panorama[y*STRIDE+128:y*STRIDE+134]=panorama[y*STRIDE:y*STRIDE+6]
    tile_offset=32;map_offset=tile_offset+len(tiles);attr_offset=map_offset+len(refs)
    header=struct.pack('<4s6H16B',b'GAU1',WIDTH,HEIGHT,256,tile_offset,map_offset,attr_offset,*dac)
    pack=header+tiles+refs+attrs
    assert len(pack)<=PANORAMA
    pack+=bytes(PANORAMA-len(pack))+panorama
    assert len(pack)<=131072
    if level==0:(OUT/'expected.dac').write_bytes(expected)
    im=Image.new('RGB',(WIDTH,HEIGHT))
    im.putdata([((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85) for c in expected])
    im.save(OUT/f'level{level+1}.png')
    # Preserve a clean background and separate occupancy from visual tile IDs.
    # CPU object arrays were identified by write traces in capture_monsters.lua.
    if len(cpu)!=65536 or cpu[0xa3]!=level:raise ValueError(('Wrong captured level',level))
    base_refs=bytearray(refs);base_attrs=bytearray(attrs)
    blocked=bytearray(3840);occupancy=bytearray(3840);actors=bytearray(128*8)
    seeds=[];objects=[];unsupported=[]
    enemy_art=bytearray()
    for kind in (0x12,0x13,0x14,22,26):
        base=cpu[0xbf92+(kind-0x12)*6+cpu[0x0b]//2]
        if not base:
            base=cpu[0xbf92+(kind-0x12)*6+cpu[0x0c]//2]
            if base:base+=16
        for direction in range(8):
            index=base+direction if base else 0
            enemy_art.extend(cpu[a+index] for a in (0xb54e,0xb62b,0xb708,0xb7e5))
            enemy_art.append(cpu[0xb942+index]&3)
    sorcerer_art=enemy_art[120:160];teleporter_art=enemy_art[160:];del enemy_art[120:]
    enemy_art.extend(death_art)
    for y in range(30):
        for x in range(32):
            if cpu[0x300+y*4+x//8] & (1<<(x%8)):
                for dy in (0,1):
                    for dx in (0,1):blocked[(y*2+dy)*64+x*2+dx]=1
    for i in range(2,128):
        kind=cpu[0x400+i]
        if not kind:continue
        x,y=cpu[0x480+i]//4,cpu[0x500+i]//4
        objects.append(dict(slot=i,x=x,y=y,kind=kind,state=cpu[0x580+i]))
        if x>62 or y>58:raise ValueError(('object outside world',level,i,x,y))
        if kind in (3,0x12,0x13,0x14,21,22,23,0x18,25,26,27) or 0x1c<=kind<=0x2d:
            slot=i;direction=0;drawn=1
            if kind in (3,0x12,0x13,0x14,21,22,23,0x18,25,26,27):
                first=refs[y*64+x];choices=[first] if kind==27 else [first] if kind==21 else [cpu[0xb54e+cpu[0xbb90+3]]] if kind==3 else [teleporter_art[d*5] if kind==26 else slime_art[d*5] if kind==25 else sorcerer_art[d*5] if kind==22 else enemy_art[(3 if kind==24 else 1 if kind==23 else kind-0x12)*40+d*5] for d in range(9 if kind==25 else 8)]
                drawn=int(first in choices)
                direction=8 if kind==25 else choices.index(first) if drawn else 0
                if kind in (25,27):
                    for dy in (0,1):
                        for dx in (0,1):
                            refs[(y+dy)*64+x+dx]=0;attrs[(y+dy)*64+x+dx]=0
                for dy in (0,1):
                    for dx in (0,1):
                        base_refs[(y+dy)*64+x+dx]=0
                        base_attrs[(y+dy)*64+x+dx]=0
            record=(x,y,kind,direction,cpu[0x580+i] if kind in (3,22,25,26) else max(1,cpu[0x580+i]&127),drawn,cpu[0x600+i])
            actors[slot*8:slot*8+8]=struct.pack('<6BH',*record)
            seeds.append(dict(slot=slot,nes_slot=i,x=x,y=y,kind=kind))
            for dy in (0,1):
                for dx in (0,1):occupancy[(y+dy)*64+x+dx]=slot+1
        else:
            if 0x12<=kind<=0x2d:unsupported.append(objects[-1])
            # Pressure plates are floor: players, enemies and projectiles
            # pass over them; the center-contact lookup triggers their chain.
            # $36..$3b/$3e..$3f have ROM flags $20, like floor objects.
            # They have no blocking footprint or projectile interception.
            if kind not in (10,11,12,54,55,56,57,58,59,62,63,71):
                for dy in (0,1):
                    for dx in (0,1):blocked[(y+dy)*64+x+dx]=1
    # Prefer the old debug cross; reclaim its slot only when real enemy
    # artwork needs it. The fallback reuses an existing EXIT glyph.
    player_tile=244;marker_tile=27;pack=bytearray(pack)
    if reserve_marker:
        free=set(range(256))-set(refs)-set(range(128,192))
        for table in (enemy_art,slime_art,sorcerer_art):
            free-={table[i] for i in range(len(table)) if i%5<4}
        marker_tile=248 if 248 in free else 27
        marker=bytearray()
        for y in range(8):
            pixels=[2 if x in (3,4) or y in (3,4) else 0 for x in range(8)]
            marker.extend(sum(pixels[h+j]<<(6-2*j) for j in range(4)) for h in (0,4))
        if marker_tile==248:pack[32+marker_tile*16:32+(marker_tile+1)*16]=marker
    # Reserved pre-panorama space: object lookup and connected door groups.
    interaction=bytearray(3840);groups=bytearray(128)
    doors={(o['x'],o['y']):o['slot'] for o in objects if o['kind'] in (13,14)}
    for o in objects:
        if o['kind'] in (1,4,5,10,11,12,13,14,16,17,0x2e,0x2f,0x30,0x31,0x32,0x33,0x34,0x35,0x4b) or 0x40<=o['kind']<=0x46:
            for yy in range(o['y'],o['y']+2):
                for xx in range(o['x'],o['x']+2):interaction[yy*64+xx]=o['slot']+1
    group=0
    while doors:
        group+=1;pending=[next(iter(doors))]
        while pending:
            xy=pending.pop()
            if xy not in doors:continue
            groups[doors.pop(xy)]=group
            x,y=xy;pending.extend(((x-2,y),(x+2,y),(x,y-2),(x,y+2)))
    # NES $66..$68 are the three pressure-plate removal chains. They include
    # both the matching walls and the plates; $0580 stores each next slot.
    for chain in range(3):
        slot=cpu[0x66+chain];visited=set()
        if slot>=128:continue
        group+=1
        while slot<128:
            assert slot not in visited, ('Switch chain cycle',level,chain,slot)
            visited.add(slot);groups[slot]=group;slot=cpu[0x580+slot]
    pack[11840:15680]=interaction;pack[15680:15808]=groups
    # Mutable object kind/state and original elf arrows fit the reserved gap.
    pack[15808:15936]=cpu[0x400:0x480]
    pack[15936:16064]=cpu[0x580:0x600]
    arrows=bytearray()
    for direction in range(8):
        index=(cpu[0xa6]&3)*8+direction
        tile,attr=cpu[0xb8c2+index],cpu[0xb902+index]
        for y in range(8):
            yy=7-y if attr&128 else y
            pixels=[]
            for x in range(8):
                bit=x if attr&64 else 7-x
                pixels.append(((ppu[tile*16+yy]>>bit)&1)|(((ppu[tile*16+yy+8]>>bit)&1)<<1))
            arrows.extend(sum(pixels[h+j]<<(6-2*j) for j in range(4)) for h in (0,4))
    pack[16064:16192]=arrows
    pack[16192:16352]=enemy_art
    regions={'LEVEL_ENEMY_ART':16192,'LEVEL_OBJECT_KIND':15808,'LEVEL_OBJECT_STATE':15936,'LEVEL_ARROWS':16064}
    for name,data in [('LEVEL_BASE_MAP',base_refs),('LEVEL_BASE_ATTR',base_attrs),
                      ('LEVEL_BLOCKED',blocked),('LEVEL_OCCUPANCY',occupancy),('LEVEL_ACTORS',actors)]:
        regions[name]=len(pack);pack.extend(data)
    # Preserve source state; the CHR region becomes the streamed speech bank.
    regions['LEVEL_NES_RAM']=len(pack);native_ram=bytearray(cpu[:2048])
    # Mutable wall connectivity includes destructible walls as well as the
    # original bitmap. Runtime clears their bit and redraws eight neighbors.
    for o in objects:
        if o['kind'] in (4,5,6,7,8,9):
            native_ram[0x300+(o['y']//2)*4+o['x']//16] |= 1<<((o['x']//2)&7)
    pack.extend(native_ram)
    regions['LEVEL_NES_CHR']=len(pack);pack.extend(ppu[:7700])
    # ROM renderer $a645: two walking poses and an attack pose, eight facings.
    # $1f selects the character within the currently mapped sprite CHR bank.
    signature=bytes.fromhex('7f '*16+'80 84 88 8c 90 8d 89 85')
    table=rom.find(signature)
    assert table>=16 and rom.find(signature,table+1)==-1
    frames=bytearray()
    for pose in range(1,4):
        for direction in range(8):
            index=((pose*2|(cpu[0x1f]&1))*8)+direction
            flip=direction>=5
            for quadrant in range(4):
                tile=rom[table+quadrant*96+index]
                for y in range(8):
                    pixels=[]
                    for x in range(8):
                        bit=x if flip else 7-x
                        pixels.append(((ppu[tile*16+y]>>bit)&1)|(((ppu[tile*16+y+8]>>bit)&1)<<1))
                    frames.extend(sum(pixels[h+j]<<(6-2*j) for j in range(4)) for h in (0,4))
    # Native hero art is in HEROES.DAT. Runtime needs only a projectile tile
    # and the 513-byte GUI table here; retain a small aligned reserve.
    regions['LEVEL_PLAYER_FRAMES']=len(pack);pack.extend(frames[:588])
    # Reuse reserved bytes beyond the projectile and 513-byte GUI tables;
    # neither the level pack size nor the 128K runtime map grows.
    assert len(sorcerer_art)==40 and 548>=16+513
    regions['LEVEL_SORCERER_ART']=regions['LEVEL_PLAYER_FRAMES']+548
    pack[regions['LEVEL_SORCERER_ART']:regions['LEVEL_SORCERER_ART']+40]=sorcerer_art
    # Native drawing emulates queue occupancy, not NES PPU queue payloads.
    # Reuse $0140..$0167 for eight tail metatile descriptors; the old arrow
    # area is already occupied by the level-up sound stream.
    regions['LEVEL_DRAGON_TAIL_ART']=regions['LEVEL_NES_RAM']+0x140
    if 72 in cpu[0x402:0x480]:
        tail=bytearray()
        for frame in range(8):
            index=cpu[0xbbd8]+frame
            tail.extend(cpu[a+index] for a in (0xb54e,0xb62b,0xb708,0xb7e5))
            tail.append(cpu[0xb942+index]&3)
        base=regions['LEVEL_DRAGON_TAIL_ART'];pack[base:base+40]=tail
    regions['LEVEL_ARMOUR_DAMAGE']=16352
    pack[16352:16376]=cpu[0x9f4e:0x9f66]
    assert regions['LEVEL_SORCERER_ART']+40==len(pack)
    # Background transformations use each level's NES object art/palette tables.
    regions['LEVEL_OBJECT_ART']=len(pack)
    for kind in range(76):
        index=cpu[0xbb90+kind]
        if kind==21:
            index=cpu[0xbf92+3*6+cpu[0x0b]//2]
            if not index:
                index=cpu[0xbf92+3*6+cpu[0x0c]//2]
                if index:index+=16
        pack.extend(cpu[a+index] for a in (0xb54e,0xb62b,0xb708,0xb7e5))
        pack.append(cpu[0xb942+index]&3)

    regions['LEVEL_WALL_ART']=len(pack)
    pack.extend(cpu[a+i] for i in range(1,95) for a in (0xb54e,0xb62b,0xb708,0xb7e5))
    regions['LEVEL_SLIME_ART']=len(pack);pack.extend(slime_art)
    # Kind 26 uses 32 consecutive CHR tiles with a shared palette.
    # Keep its two-byte descriptor in the unused level-info tail.
    assert not any(teleporter_art) or all(teleporter_art[d*5+q]==teleporter_art[0]+d*4+q for d in range(8) for q in range(4))
    assert len(set(teleporter_art[4::5]))==1
    regions['LEVEL_TELEPORTER_ART']=11821
    pack[11821:11823]=bytes((teleporter_art[0],teleporter_art[4]))
    sprite_nes=[ppu[0x3f11+(cpu[0x202]&3)*4+i]&63 for i in range(3)]
    sprite_dac=[round(RGB[c][0]*7/255)|(round(RGB[c][1]*7/255)<<3)|(round(RGB[c][2]*3/255)<<6) for c in sprite_nes]
    info=struct.pack('<4s6B',b'LEV2',level,cpu[0x480]//4,cpu[0x500]//4,player_tile,marker_tile,len(seeds))
    pack[11808:11808+len(info)]=info
    pack[11818:11821]=bytes(sprite_dac)
    # The NES changes CHR banks without moving/re-enqueuing blocked actors.
    # Carry the other bank in obsolete CHR-dump sectors, relocated at load.
    from level_animation import alternate,SOURCE,SIZE
    pack[SOURCE:SOURCE+SIZE]=alternate(cpu,chr_rom,original_tiles,tiles)
    pack[11823]=cpu[0x0a]
    from sfx_storage import install
    install(pack)
    from export_special_art import install as install_special
    install_special(pack,cpu)
    assert len(pack)<=131072
    (OUT/f'LVL{level:03d}.DAT').write_bytes(pack)
    if level==0:(OUT/'LEVEL1.DAT').write_bytes(pack)
    defines={'LEVEL_WIDTH':WIDTH,'LEVEL_HEIGHT':HEIGHT,'LEVEL_MAP_W':64,'LEVEL_MAP_H':60,
             'LEVEL_STRIDE':STRIDE,'LEVEL_PANORAMA':PANORAMA,'LEVEL_PACK_SIZE':len(pack),
             'LEVEL_TILES':tile_offset,'LEVEL_MAP':map_offset,'LEVEL_ATTR':attr_offset,
             'LEVEL_INTERACTION':11840,'LEVEL_DOOR_GROUP':15680,'PLAYER_START_X':18,'PLAYER_START_Y':10,'LEVEL_INFO':11808,'LEVEL_COUNT':101,**regions}
    if level==0:(OUT/'level.h').write_text('/* Generated by tools/export_level.py. */\n'+''.join(
        f'#define {k} {v}UL\n' for k,v in defines.items())+
        'static const u8 bg_sequence[256] PROGMEM={'+','.join(map(str,codec['s240_bg_sequence']))+'};\n'+
        'static const u8 bg_encode[256] PROGMEM={'+','.join(map(str,codec['s240_bg_encode']))+'};\n')
    report=dict(id=level,label='Attract demo' if level==100 else f'Level {level+1}',width=WIDTH,height=HEIGHT,spi_bytes=len(pack),spi_capacity=131072,
                spi_remaining=131072-len(pack),map_cells=len(refs),tiles=256,
                palette_dac=dac,player_palette_dac=sprite_dac,player_palette_nes=sprite_nes,player_frames=24,rom_sha256=hashlib.sha256(rom).hexdigest(),
                ppu_sha256=hashlib.sha256(ppu).hexdigest(),
                pack_sha256=hashlib.sha256(pack).hexdigest(),
                regions=regions,initial_actors=seeds,objects=objects,unsupported_actors=unsupported,dragon_art=dragon_art,player_start=[cpu[0x480]//4,cpu[0x500]//4],player_tile=player_tile,marker_tile=marker_tile,
                scope='Decoded level with base map, occupancy, native prototype actors, and preserved NES RAM/CHR. Unsupported object mechanics are not implemented.')
    (OUT/f'level{level+1}.json').write_text(json.dumps(report,indent=2)+'\n')
    if not quiet:print(json.dumps(report,indent=2))
    return report

if __name__=='__main__':export_level()

