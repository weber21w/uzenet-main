"""Source Moldorm assets shared by the stress arena and bundled boss program."""
import json,re,shutil
from pathlib import Path
from room_pack import read_pack
from ladx_rooms import assembly_bytes
from pack_sprites import encode,pack,unpack
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/boss'

def packed_atlas(data,base,frames):
    result=bytearray(data);converted={}
    for frame,palette in frames:
        record=frame*150
        for at in (record+20,int.from_bytes(data[record+148:record+150],'little')-base):
            raw=unpack(data[at:at+128]);assert set(raw)<=set(palette),(frame,set(raw),palette)
            v=[palette.index(c) for c in raw]
            packed=bytes((v[i]<<6)|(v[i+1]<<4)|(v[i+2]<<2)|v[i+3] for i in range(0,256,4))
            if at in converted:assert converted[at]==packed,'Shared art has incompatible palette encoding'
            converted[at]=packed
    for at,packed in converted.items():result[at:at+128]=packed+bytes(64)
    return bytes(result)

def main():
    OUT.mkdir(exist_ok=True)
    p=read_pack((ROOT/'default/rooms/packs/1_06_00_0.RPK').read_bytes())['parts']
    obj=p['sprites_4bpp']
    source=(ROOT/'disassembly/src/code/entities/04_moldorm.asm').read_text()
    table=assembly_bytes(source.split('Data_004_57F2::')[1].split('MoldormSpriteVariants::')[0]);assert len(table)==256
    frames=[];pictures=[]
    for pose in range(8):
        ink=[0]*1024
        for dy,dx,tile,attr in zip(*[iter(table[pose*32:pose*32+32])]*4):
            dx=(dx-256 if dx&128 else dx)+8;dy=(dy-256 if dy&128 else dy)+8
            v=unpack(obj[tile*32:(tile+2)*32]);assert any(v),'Missing boss VRAM sheet'
            for y in range(16):
                for x in range(8):
                    c=v[(15-y if attr&64 else y)*8+(7-x if attr&32 else x)]
                    at=(dy+y)*32+dx+x
                    if c and not ink[at]:ink[at]=(0,12,13,15)[c]
        pictures.append(ink)
        for q in range(4):frames.append(pack([ink[(q//2*16+y)*32+q%2*16+x] for y in range(16) for x in range(16)]))
    for tile in (0x70,0x72,0x74,0x76):
        v=unpack(obj[tile*32:(tile+2)*32]);assert any(v)
        frames.append(pack([(0,12,13,15)[v[y*8+(x if x<8 else 15-x)]] for y in range(16) for x in range(16)]))
    atlas,shared,stats=encode(frames,0xa000);assert 0xa000+len(atlas)<=0xf000
    (OUT/'BOSSREF.DAT').write_bytes(atlas)
    (OUT/'BOSS.DAT').write_bytes(packed_atlas(atlas,0xa000,[(i,(0,12,13,15)) for i in range(36)]))
    from link_sprites import state_pixels
    rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
    fall_frames=[pack([(0,5,6,7)[c] for c in state_pixels(rom,state)]) for state in (0x55,0x56,0x57)]
    from compile_rooms import load
    from room_assets import pixels
    world=json.loads((ROOT/'default/world/manifest.json').read_text())
    record=next(r['record'] for r in world['slots'] if r['group']=='indoors_a' and r['index']==6)
    native=load(rom,world['rooms'][record],1,6,0,0,equipped=False)
    # HeartContainerSpriteVariants: AA/AA, OBJ palette 4, right half X-flipped.
    half=[*pixels(native['g'].vram[0][0xaa0:0xab0]),*pixels(native['g'].vram[0][0xab0:0xac0])]
    assert any(half)
    fall_frames.append(pack([(0,12,13,15)[half[y*8+(x if x<8 else 15-x)]] for y in range(16) for x in range(16)]))
    fall_frames.append(pack([(0,5,6,7)[c] for c in state_pixels(rom,0x6c)]))
    cello_parts=read_pack((ROOT/'default/rooms/packs/1_02_00_0.RPK').read_bytes())['parts']
    cello_obj=cello_parts['sprites_4bpp']
    for tiles,palette in (((0x70,0x72),(0,12,13,15)),((0x6c,None),(0,5,6,7)),((0x6c,0x6e),(0,5,6,7))):
        halves=[unpack(cello_obj[t*32:(t+2)*32]) if t is not None else [0]*128 for t in tiles]
        assert any(halves[0])
        fall_frames.append(pack([palette[halves[x//8][y*8+x%8]] for y in range(16) for x in range(16)]))
    fall,_,_=encode(fall_frames,0x1000)
    assert 0x1000+len(fall)<=0x1900
    (OUT/'FALLREF.DAT').write_bytes(fall)
    (OUT/'FALL.DAT').write_bytes(packed_atlas(fall,0x1000,[(i,(0,12,13,15) if i in (3,5) else (0,5,6,7)) for i in range(8)]))
    normal=(ROOT/'default/combat/SPRITES.DAT').read_bytes()
    (OUT/'ARENART.DAT').write_bytes(packed_atlas(normal,0x6c00,[(i,(0,5,6,7) if i<29 or (i<93 and i&1) else (0,5,14,7)) for i in [*range(29),*range(69,95)]]))
    meta=json.loads((ROOT/'default/combat/dungeons.json').read_text())
    room=next(r for r in meta['rooms'] if r['name']=='1_06_00_0')
    size=int(re.search(r'OPENING_BYTES (\d+)',(ROOT/'default/combat/opening.h').read_text())[1])
    raw=bytearray((ROOT/'default/combat/D00.DAT').read_bytes()[room['index']*size:(room['index']+1)*size])
    pal=p['palettes_dac'][32:36]
    for bg in range(8):
        for dst,src in ((12,1),(13,2),(15,3)):raw[11960+bg*16+dst]=pal[src]
    (OUT/'ARENAREF.DAT').write_bytes(raw)
    bg_palettes=[];bg_index=[]
    for cell in range(320):
        v=unpack(raw[cell*32:cell*32+32]);palette=tuple(sorted(set(v)))
        assert len(palette)<=4,(cell,palette)
        palette=palette+(0,)*(4-len(palette))
        if palette not in bg_palettes:bg_palettes.append(palette)
        bg_index.append(bg_palettes.index(palette));v=[palette.index(c) for c in v]
        raw[cell*32:cell*32+32]=bytes((v[i]<<6)|(v[i+1]<<4)|(v[i+2]<<2)|v[i+3] for i in range(0,64,4))+bytes(16)
    (OUT/'ARENA.DAT').write_bytes(raw)
    cello_room=next(r for r in meta['rooms'] if r['name']=='1_02_00_0')
    cello=bytearray((ROOT/'default/combat/D00.DAT').read_bytes()[cello_room['index']*size:(cello_room['index']+1)*size])
    import textwrap
    from export_ladx import SRC,rgb_values,dac
    from ladx_rooms import section
    mapping=assembly_bytes(re.sub(r'(?<![\w$])0(?!\w)', '$00',(SRC/'data/codepoint_to_tile.asm').read_text()))
    for index,(filename,label) in enumerate((('dialog_2.asm','100'),('dialog_3.asm','150'))):
        text=(SRC/'text'/filename).read_text().split(f'Dialog{label}::')[1].split('dialog_text',1)[1].split('\n',1)[0]
        text=''.join(re.findall(r'"([^"]*)"',text))
        rows=textwrap.wrap(text,16)
        if len(rows)&1:rows.append('')
        encoded=bytes([len(rows)//2,*[mapping[ord(c)] for row in rows for c in row.ljust(16)]])
        assert len(encoded)<=160
        cello[16000+index*160:16000+index*160+len(encoded)]=encoded
    (OUT/'CELLOREF.DAT').write_bytes(cello)
    cello_index=[]
    for cell in range(320):
        v=unpack(cello[cell*32:cell*32+32]);palette=tuple(sorted(set(v)))
        assert len(palette)<=4
        palette=palette+(0,)*(4-len(palette))
        if palette not in bg_palettes:bg_palettes.append(palette)
        cello_index.append(bg_palettes.index(palette));v=[palette.index(c) for c in v]
        cello[cell*32:cell*32+32]=bytes((v[i]<<6)|(v[i+1]<<4)|(v[i+2]<<2)|v[i+3] for i in range(0,64,4))+bytes(16)
    (OUT/'CELLO.DAT').write_bytes(cello)
    cycle=rgb_values(section('code/entities/bank36.asm','InstrumentPalette'))
    assert len(cycle)==32
    cello_colors=[dac(tuple((v>>3)*255//31 for v in c)) for c in cycle]

    music=(ROOT/'default/music/19.GBR').read_bytes();defeat=(ROOT/'default/music/5E.GBR').read_bytes()
    assert 0xc000+len(music)<=0xdb00 and 0xdb00+len(defeat)<=0xf000
    (OUT/'MOLDORM.GBR').write_bytes(music);(OUT/'DEFEAT.GBR').write_bytes(defeat)
    heart_music=(ROOT/'default/music/25.GBR').read_bytes()
    after_music=(ROOT/'default/music/18.GBR').read_bytes()
    assert 0x7800+len(heart_music)<=0x8800 and 0x8800+len(after_music)<0x9000
    (OUT/'HEART.GBR').write_bytes(heart_music);(OUT/'AFTER.GBR').write_bytes(after_music)
    import export_sfx
    export_sfx.OUT=OUT
    export_sfx.EFFECTS=export_sfx.EFFECTS+[('ROAM',2,0x1b),('EXPLODE',2,0x1a),('FALL',0,8)]
    export_sfx.LIMITS={'ROAM':16,'EXPLODE':32}
    export_sfx.main()
    (OUT/'OBTAIN.GBR').write_bytes((ROOT/'default/music/1B.GBR').read_bytes())
    (OUT/'CELLO.GBR').write_bytes((ROOT/'default/music/20.GBR').read_bytes())
    assert (OUT/'OBTAIN.GBR').stat().st_size<=0xe00 and (OUT/'CELLO.GBR').stat().st_size<=0x2000
    components=('ARENA.DAT','BOSS.DAT','ARENART.DAT','MOLDORM.GBR','DEFEAT.GBR','SFX.DAT','FALL.DAT','HEART.GBR','AFTER.GBR','CELLO.DAT','OBTAIN.GBR','CELLO.GBR')
    combined=b''.join((OUT/name).read_bytes() for name in components)
    (OUT/'MOLDORM.DAT').write_bytes(combined)
    (OUT/'boss.h').write_text(f'#define BOSS_BUNDLE_BYTES {len(combined)}UL\n#define BOSS_CELLO 225\n#define BOSS_SPARKLE 226\n#define BOSS_OBTAIN_MUSIC_BYTES {(OUT/"OBTAIN.GBR").stat().st_size}U\n#define BOSS_CELLO_MUSIC_BYTES {(OUT/"CELLO.GBR").stat().st_size}U\n#define BOSS_FALL 220\n#define BOSS_HEART 223\n#define BOSS_HOLD 224\n#define BOSS_HEART_MUSIC_BYTES {len(heart_music)}U\n#define BOSS_AFTER_MUSIC_BYTES {len(after_music)}U\n#define BOSS_HEART_COLOR1 {p["palettes_dac"][49]}U\n#define BOSS_HEART_COLOR2 {p["palettes_dac"][50]}U\n#define BOSS_HEART_COLOR3 {p["palettes_dac"][51]}U\n#define BOSS_FALL_ATLAS 0x1000U\n#define BOSS_FALL_BYTES {len(fall)}U\n#define BOSS_ATLAS 0xa000U\n#define BOSS_BYTES {len(atlas)}U\n#define BOSS_ROOM_BYTES {len(raw)}U\n#define BOSS_HEAD 184\n#define BOSS_BODY 216\n#define BOSS_MUSIC_BYTES {len(music)}U\n#define BOSS_DEFEAT_BYTES {len(defeat)}U\n')
    (OUT/'boss.json').write_text(json.dumps(dict(source_room=room['name'],context=room['index'],frames=len(frames),bytes=len(atlas),flat_bytes_saved=shared,stats=stats),indent=2))
    lookup=(ROOT/'default/combat/lookup.s').read_text()
    tables=[('boss_expand',(0,12,13,15)),('link_expand',(0,5,6,7)),('blade_expand',(0,5,14,7))]+[(f'arena_bg_expand_{i}',p) for i,p in enumerate(bg_palettes)]
    for name,palette in tables:
        if name=='arena_bg_expand_0':lookup+='\n.global arena_bg_expand\n'
        section='arena_bg_expand' if name.startswith('arena_bg_expand_') else name
        lookup+=f'\n.section .progmem.data.{section},"a",@progbits\n.balign 256\n.global {name}\n{name}:\n'
        if name=='arena_bg_expand_0':lookup+='arena_bg_expand:\n'
        values=[]
        for n in range(256):
            for shift in (4,0):values.append(palette[(n>>(shift+2))&3]*16+palette[(n>>shift)&3])
        for i in range(0,512,16):lookup+=' .byte '+','.join(map(str,values[i:i+16]))+'\n'
    (OUT/'lookup.s').write_text(lookup)
    with (OUT/'boss.h').open('a') as f:
        # Keep the small, frequently consulted sprite headers in flash; art stays in SPI.
        headers=[normal[i*150:i*150+20]+normal[i*150+148:i*150+150] for i in [*range(29),*range(69,95)]]
        headers += [atlas[i*150:i*150+20]+atlas[i*150+148:i*150+150] for i in range(36)]
        headers += [fall[i*150:i*150+20]+fall[i*150+148:i*150+150] for i in range(8)]
        f.write('static const u8 arena_meta[][22] PROGMEM={'+','.join('{'+','.join(map(str,h))+'}' for h in headers)+'};\n')
        f.write('const u8 arena_bg_index[] PROGMEM={'+','.join(map(str,bg_index+cello_index))+'};\n')
        f.write('static const u8 cello_colors[] PROGMEM={'+','.join(map(str,cello_colors))+'};\n')
        f.write('const u16 arena_row_pair[] PROGMEM={'+','.join(str((i//20)|((i%20//2)<<8)) for i in range(360))+'};\n')
    print('Background expansion palettes:',len(bg_palettes))
    (OUT/'lookup.s').touch()
    print('Moldorm:',len(frames),'partitioned frames;',len(atlas),'SPI bytes; room',room['index'])

if __name__=='__main__':main()
