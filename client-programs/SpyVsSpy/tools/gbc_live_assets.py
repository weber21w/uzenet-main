#!/usr/bin/env python3
"""Extract a source-art locomotion scene for the native live-input slice.

Room/world gameplay is incomplete. Metasprites and CHR are decoded directly
from their original cartridge tables, including the black-spy upload offset.
"""
from pathlib import Path
import struct
from gbc_port import ROOT,OUT,ROM,source,write,record,digest
from gbc_scene import render,colors
from gbc_logic_assets import offset
D=OUT/'live'


def main():
    b=source();D.mkdir(parents=True,exist_ok=True);ref=OUT/'reference'
    v=[(ref/f'demo-000.vram{i}').read_bytes() for i in (0,1)];oam=(ref/'demo-000.oam').read_bytes()
    pals=(ref/'demo-000.bgpal').read_bytes()+(ref/'demo-000.objpal').read_bytes();lcdc=(ref/'demo-000.io').read_bytes()[0x40]
    bg,nz,forced,_,_=render(v,oam,pals,lcdc)
    frames=[];origins=[];used=set()
    for who,kind in enumerate((5,21)):
        h=0x1f11+kind*3;bk=b[h+2];h=offset(bk,int.from_bytes(b[h:h+2],'little'))
        meta,anim,art=struct.unpack_from('<HHH',b,h)
        abase=int.from_bytes(b[0x1fbf+kind*3:0x1fc1+kind*3],'little');abank=b[0x1fc1+kind*3]
        for image in range(20):
            ptr=int.from_bytes(b[offset(bk,meta+image*2):offset(bk,meta+image*2)+2],'little');at=offset(bk,ptr);n=b[at];assert n<=10
            rows=[]
            # 00:2276 uses the header upload map. Black kinds 16..23 use
            # 00:21F4, whose $2242 ADD $10 precedes the tile-byte shift.
            mapoff=offset(bk,art+image);tilegroup=(b[mapoff]+who*16)&255
            artbase=offset(abank,abase+tilegroup*16)
            for i in range(n):
                y,x,t,a=b[at+1+i*4:at+5+i*4];tileoff=artbase+(t-who*16)*16;tile=b[tileoff:tileoff+16];assert len(tile)==16
                ids=[]
                for ry in range(8):
                    yy=7-ry if a&64 else ry;lo,hi=tile[yy*2:yy*2+2]
                    for rx in range(8):
                        bit=rx if a&32 else 7-rx;c=((lo>>bit)&1)|(((hi>>bit)&1)<<1)
                        ids.append(32+(a&7)*4+c if c else None)
                used.update(q for q in ids if q is not None);rows.append((y,x,a,ids,tileoff))
            frames.append(rows);origins.append(dict(player=who,kind=kind,image=image,metasprite_bank=bk,metasprite_cpu=ptr,
                metasprite_rom_offset=at,art_upload_map_rom_offset=mapoff,art_bank=abank,art_rom_offset=artbase,
                sprite_chr_rom_offsets=[r[4] for r in rows]))
    static=[]
    for i in range(18,24):
        y,x,t,a=oam[i*4:i*4+4];tile=v[bool(a&8)][t*16:t*16+16];ids=[]
        for ry in range(8):
            yy=7-ry if a&64 else ry;lo,hi=tile[yy*2:yy*2+2]
            for rx in range(8):
                bit=rx if a&32 else 7-rx;c=((lo>>bit)&1)|(((hi>>bit)&1)<<1)
                ids.append(32+(a&7)*4+c if c else None)
        used.update(q for q in ids if q is not None);static.append((y,x,a,ids))
    rgb=colors(pals);unique=sorted({rgb[i] for i in used});assert len(unique)<=12,('OBJ colors need a per-cell extension',len(unique))
    mapping={i:i&3 for i in range(32)}
    mapping.update({i:4+unique.index(rgb[i]) for i in used});palette=bytearray(128)
    for group in range(8):
        group_colors=rgb[group*4:group*4+4]+unique
        for i,(r,g,bl) in enumerate(group_colors):palette[group*16+i]=((r*7+127)//255)|(((g*7+127)//255)<<3)|(((bl*3+127)//255)<<6)
    canonical=bytearray();attrs=bytearray()
    for ty in range(18):
        for tx in range(20):
            qs=[y*160+x for y in range(ty*8,ty*8+8) for x in range(tx*8,tx*8+8)]
            assert len({forced[q] for q in qs})==1 and len({bg[q]//4 for q in qs})==1
            attrs.append((128 if forced[qs[0]] else 0)|(bg[qs[0]]//4))
            vals=[mapping[bg[q]] for q in qs];canonical.extend((a<<4)|bb for a,bb in zip(vals[::2],vals[1::2]))
            for row in range(8):canonical.append(sum(128>>x for x in range(8) if nz[qs[row*8+x]]))
    # Build conversion keeps the source two bits/pixel footprint. AVR expands
    # these chunky rows to native tile records; source offsets remain recorded.
    chrdata=bytearray();chr_origins=[]
    for bank in range(2):
        for tile in range(256):
            source_tile=tile+256 if tile<128 else tile;at=source_tile*16
            chr_origins.append(dict(bank=bank,tile=tile,source_vram_address=0x8000+at,payload_offset=len(chrdata)))
            for row in range(8):
                low,high=v[bank][at+row*2:at+row*2+2]
                vals=[((low>>(7-x))&1)|(((high>>(7-x))&1)<<1) for x in range(8)]
                chrdata.extend(sum(c<<(6-i*2) for i,c in enumerate(vals[k:k+4])) for k in (0,4))
    scene=bytearray()
    for ty in range(18):
        for tx in range(20):
            at=0x1800+ty*32+tx;scene.extend((v[0][at],v[1][at]))
    write(D/'bg-chr.bin',chrdata);write(D/'scene-map.bin',scene);write(D/'canonical-background.bin',canonical)
    blob=bytearray()
    sprites={}
    def pattern(ids):
        pix=bytearray()
        for row in range(8):
            vals=[mapping[q] if q is not None else 0 for q in ids[row*8:row*8+8]]
            pix.extend((a<<4)|bb for a,bb in zip(vals[::2],vals[1::2]));pix.append(sum(128>>x for x,q in enumerate(ids[row*8:row*8+8]) if q is not None))
        pix=bytes(pix)
        if pix not in sprites:sprites[pix]=14400+len(blob);blob.extend(pix)
        return sprites[pix]
    lines=['/* Original ROM metasprite templates; palette and flips baked into extracted CHR. */',
        '.section .progmem.gbc_live_templates,"a",@progbits','.global gbc_live_roots,gbc_static_commands,gbc_actor_seeds,gbc_live_palette,gbc_live_attributes,gbc_live_assets,gbc_bg_chr,gbc_scene_map',
        'gbc_live_roots: .word '+','.join(f'gbc_live_pose_{i}' for i in range(40))]
    for i,rows in enumerate(frames):
        lines+=[f'gbc_live_pose_{i}: .byte {len(rows)}']
        for y,x,a,ids,_ in rows:lines+=['.byte '+','.join(map(str,(y,x,a,8))),f'.word {pattern(ids)}']
    commands=bytearray()
    for y,x,a,ids in static:commands.extend(struct.pack('<BBBBHH',y,x,a,8,pattern(ids),0))
    blob.extend(bytes((-len(blob))%32));write(D/'assets.bin',blob);write(D/'attributes.bin',attrs);write(D/'palette.bin',palette)
    write(D/'static-commands.bin',commands)
    lines+=['gbc_static_commands: .incbin "../data/gbc/live/static-commands.bin"',
        'gbc_actor_seeds: .incbin "../data/gbc/logic/actor-seeds.bin"',
        'gbc_live_palette: .incbin "../data/gbc/live/palette.bin"',
        'gbc_live_attributes: .incbin "../data/gbc/live/attributes.bin"',
        'gbc_bg_chr: .incbin \"../data/gbc/live/bg-chr.bin\"',
        'gbc_scene_map: .incbin \"../data/gbc/live/scene-map.bin\"',
        'gbc_live_assets: .incbin "../data/gbc/live/assets.bin"']
    seeds=(ref/'demo-000.wram').read_bytes()
    write(D/'assets.inc','\n'.join(lines)+'\n');write(D/'config.inc',f'#define GBC_LIVE_ASSET_BYTES {len(blob)}\n#define GBC_LIVE_ASSET_SPI_BASE 14400\n#define GBC_LIVE_STATIC_COUNT {len(static)}\n#define GBC_CACHE_COUNT 53\n#define GBC_START_ROOM0 {seeds[0x240]}\n#define GBC_START_ROOM1 {seeds[0x340]}\n')
    # Keep source-color identities alongside templates for an independent host
    # composition oracle when native actor states drive live command building.
    record(D/'templates.json',dict(templates=[[[y,x,a,ids] for y,x,a,ids,_ in rows] for rows in frames],
        static=static,mapping=mapping,background=bg,palette_rgb=unique))
    record(D/'manifest.json',dict(passed=True,scope=__doc__,original_colors=len(unique),native_patterns=len(sprites),asset_bytes=len(blob),metasprite_origins=origins,bg_chr_origins=chr_origins,background_palette_groups=8,shared_obj_colors=len(unique),
        initial_room_kinds=[(ref/'demo-000.wram').read_bytes()[0x240],(ref/'demo-000.wram').read_bytes()[0x340]],
        sources={str(p):digest(p) for p in (ROM,Path(__file__),ROOT/'tools/gbc_scene.py',OUT/'logic/actor-seeds.bin',*[ref/n for n in ('demo-000.vram0','demo-000.vram1','demo-000.oam','demo-000.bgpal','demo-000.objpal')])},
        outputs={n:digest(D/n) for n in ('assets.bin','attributes.bin','palette.bin','assets.inc','config.inc','static-commands.bin','templates.json','bg-chr.bin','scene-map.bin','canonical-background.bin')},native_full_gameplay_qualified=False))
    print('PASS: ROM metasprites/CHR extracted;',len(unique),'shared OBJ colors and eight original BG palettes;',len(sprites),'native patterns;',len(blob),'SPI asset bytes')


if __name__=='__main__':main()
