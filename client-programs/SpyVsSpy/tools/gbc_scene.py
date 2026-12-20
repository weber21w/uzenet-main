#!/usr/bin/env python3
"""Compile source-executed GBC scene data for a native compositor diagnostic.

No native gameplay is claimed. A bounded original-ROM trace supplies graphics,
OAM and palette changes; AVR code will perform admission, cache allocation,
priority-aware blits and SPI publication rather than replaying pixel frames.
"""
import argparse
import json
from pathlib import Path
import struct
import sys
from gbc_port import ROOT,OUT,ROM,DEPS,EXPECTED,digest,record,write,source


def rgb_word(w):return ((w&31)*8,((w>>5)&31)*8,((w>>10)&31)*8)


def colors(pals):
    return [rgb_word(int.from_bytes(pals[i:i+2],'little')) for i in range(0,128,2)]


def render(vram,oam,pals,lcdc,scx=0,scy=0):
    assert lcdc&128 and not lcdc&32,'Window/LCD-off path not implemented in this scene diagnostic'
    palette=colors(pals);bg=[];nz=[];forced=[];pixels=[]
    for y in range(144):
        for x in range(160):
            by=(y+scy)&255;bx=(x+scx)&255
            at=(0x1c00 if lcdc&8 else 0x1800)+(by//8)*32+bx//8
            t=vram[0][at];a=vram[1][at]
            if not lcdc&16:t=256+(t if t<128 else t-256)
            row=7-by%8 if a&64 else by%8;bit=bx%8 if a&32 else 7-bx%8
            low,high=vram[1 if a&8 else 0][t*16+row*2:t*16+row*2+2]
            c=((low>>bit)&1)|(((high>>bit)&1)<<1)
            bg.append((a&7)*4+c);nz.append(c!=0);forced.append(bool(a&128));pixels.append(bg[-1])
    h=16 if lcdc&4 else 8
    if lcdc&2:
        for y in range(144):
            admitted=[i for i in range(40) if oam[i*4]-16<=y<oam[i*4]-16+h][:10]
            for i in admitted[::-1]:
                sy,sx,t,a=oam[i*4:i*4+4];sy-=16;sx-=8
                row=y-sy;row=h-1-row if a&64 else row
                if h==16:t&=254
                low,high=vram[1 if a&8 else 0][t*16+row*2:t*16+row*2+2]
                for dx in range(8):
                    x=sx+dx
                    if not 0<=x<160:continue
                    bit=dx if a&32 else 7-dx;c=((low>>bit)&1)|(((high>>bit)&1)<<1);q=y*160+x
                    if c:
                        # CGB first-OAM priority resolves before BG priority.
                        pixels[q]=bg[q] if lcdc&1 and nz[q] and (forced[q] or a&128) else 32+(a&7)*4+c
    return bg,nz,forced,pixels,bytes(c for i in pixels for c in palette[i])


def compile_scene(a):
    source();sys.path.insert(0,str(a.deps.resolve()))
    from pyboy import PyBoy
    d=OUT/'compositor';d.mkdir(parents=True,exist_ok=True)
    local=d/'source.gbc';write(local,ROM.read_bytes())
    start=OUT/'reference/demo-000.state'
    p=PyBoy(str(local),window='null',sound_emulated=False,cgb=True);p.set_emulation_speed(0)
    def span(bank,address,n):return bytes(p.memory[bank,address:address+n-1]+[p.memory[bank,address+n-1]])
    frames=[]
    try:
        with start.open('rb') as f:p.load_state(f)
        for i in range(a.frames):
            v=[span(b,0x8000,8192) for b in (0,1)];o=bytes(p.memory[0xfe00:0xfea0]);pal=bytearray()
            for ix,data in ((0xff68,0xff69),(0xff6a,0xff6b)):
                old=p.memory[ix]
                for j in range(64):p.memory[ix]=j;pal.append(p.memory[data])
                p.memory[ix]=old
            lcdc=p.memory[0xff40];sx=p.memory[0xff43];sy=p.memory[0xff42]
            bg,nz,forced,ids,rgb=render(v,o,pal,lcdc,sx,sy)
            # Post-VBlank memory is the input to the following displayed
            # picture. End-of-frame OAM may already belong to another epoch.
            p.tick(1,True,False)
            actual=p.screen.image.convert('RGB').tobytes()
            if actual!=rgb:
                from PIL import Image
                Image.frombytes('RGB',(160,144),rgb).save(d/'memory-render.png')
                p.screen.image.save(d/'source-render.png')
                record(d/'render-failure.json',dict(frame=i,lcdc=lcdc,scx=sx,scy=sy,ly=p.memory[0xff44],
                    differences=[(q%160,q//160) for q in range(23040) if actual[q*3:q*3+3]!=rgb[q*3:q*3+3]][:800],
                    scroll=p.screen.tilemap_position_list))
                raise AssertionError(('Source renderer mismatch',i,sum(x!=y for x,y in zip(actual,rgb))))
            assert sx%8==0 and sy%8==0,'Fine scroll needs mixed-cell priority masks'
            frames.append(dict(vram=v,oam=o,pals=bytes(pal),lcdc=lcdc,bg=bg,nz=nz,forced=forced,ids=ids,rgb=rgb))
    finally:p.stop(save=False)
    assert frames[0]['rgb']==(OUT/'reference/demo-000.rgb').read_bytes()
    # Give identities identical color trajectories one stable native slot.
    used_by_frame=[]
    # Include actual opaque OBJ colors hidden by BG, not unused palette entries.
    for f in frames:
        used=set(f['bg']+f['ids']);h=16 if f['lcdc']&4 else 8
        for i in range(40):
            y,x,t,at=f['oam'][i*4:i*4+4]
            if not (f['lcdc']&2 and 0<y<160 and 0<x<168):continue
            if h==16:t&=254
            raw=f['vram'][bool(at&8)][t*16:t*16+h*2]
            for row in range(h):
                for bit in range(8):
                    c=((raw[row*2]>>bit)&1)|(((raw[row*2+1]>>bit)&1)<<1)
                    if c:used.add(32+(at&7)*4+c)
        used_by_frame.append(used)
    used=set.union(*used_by_frame)
    trajectories={i:tuple(colors(f['pals'])[i] for f in frames) for i in used}
    edges={i:set() for i in used}
    for k,active in enumerate(used_by_frame):
        for i in active:
            edges[i].update(j for j in active if trajectories[i][k]!=trajectories[j][k])
    mapping={}
    while len(mapping)<len(used):
        i=max(used-mapping.keys(),key=lambda i:(len({mapping[j] for j in edges[i] if j in mapping}),len(edges[i]),-i))
        busy={mapping[j] for j in edges[i] if j in mapping}
        mapping[i]=next(c for c in range(64) if c not in busy)
    slots=max(mapping.values())+1
    assert slots<=16,('Stable slots need a multi-palette extension',slots)
    groups=[]
    for slot in range(slots):
        trajectory=[];last=(0,0,0)
        for k,active in enumerate(used_by_frame):
            values={trajectories[i][k] for i in active if mapping[i]==slot}
            assert len(values)<=1
            if values:last=next(iter(values))
            trajectory.append(last)
        groups.append(trajectory)
    def background(f):
        out=bytearray();attrs=bytearray()
        for ty in range(18):
            for tx in range(20):
                qs=[(y*160+x) for y in range(ty*8,ty*8+8) for x in range(tx*8,tx*8+8)]
                pri={f['forced'][q] for q in qs};assert len(pri)==1
                attrs.append(128 if pri=={True} else 0)
                vals=[mapping[f['bg'][q]] for q in qs]
                out.extend((v<<4)|w for v,w in zip(vals[::2],vals[1::2]))
                for row in range(8):out.append(sum(128>>x for x in range(8) if f['nz'][qs[row*8+x]]))
        return bytes(out),bytes(attrs)
    backgrounds=[background(f) for f in frames]
    blob=bytearray(backgrounds[0][0]);sprite_base=len(blob);sprites={};commands=[]
    sprite_keys=[]
    for f in frames:
        cmd=[];h=16 if f['lcdc']&4 else 8
        for i in range(40):
            y,x,t,at=f['oam'][i*4:i*4+4]
            if not (f['lcdc']&2 and 0<y<160):cmd.append((0,0,0,h,0));continue
            if not 0<x<168:cmd.append((y,x,at,h,0));continue
            if h==16:t&=254
            tile=bytearray()
            for row in range(h):
                yy=h-1-row if at&64 else row;off=t*16+yy*2
                low,high=f['vram'][bool(at&8)][off:off+2];vals=[];mask=0
                for dx in range(8):
                    bit=dx if at&32 else 7-dx;c=((low>>bit)&1)|(((high>>bit)&1)<<1)
                    vals.append(mapping[32+(at&7)*4+c] if c else 0)
                    if c:mask|=128>>dx
                tile.extend((v<<4)|w for v,w in zip(vals[::2],vals[1::2]));tile.append(mask)
            tile=bytes(tile)
            if tile not in sprites:
                sprites[tile]=len(blob);blob.extend(tile)
                sprite_keys.append(dict(source_vram_bank=int(bool(at&8)),source_tile=t,source_palette=at&7,
                    source_flags=at,height=h,payload_offset=sprites[tile]))
            cmd.append((y,x,at,h,sprites[tile]))
        commands.append(cmd)
    command_base=len(blob)
    for cmd in commands:
        for y,x,flags,h,address in cmd:blob.extend(struct.pack('<BBBBHH',y,x,flags,h,address,0))
    palette_base=len(blob)
    for k in range(len(frames)):
        pal=bytearray(16)
        for i,trajectory in enumerate(groups):
            r,g,b=trajectory[k];pal[i]=((r*7+127)//255)|(((g*7+127)//255)<<3)|(((b*3+127)//255)<<6)
        blob.extend(pal)
    patch_base=len(blob);patches=[]
    for i in range(len(frames)):
        current,attrs=backgrounds[i];previous=backgrounds[(i-1)%len(frames)][0];changes=[]
        for cell in range(360):
            if current[cell*40:cell*40+40]!=previous[cell*40:cell*40+40] or attrs[cell]!=backgrounds[(i-1)%len(frames)][1][cell]:
                changes.append((cell,attrs[cell],len(blob)));blob.extend(current[cell*40:cell*40+40])
        ptr=len(blob)
        for cell,attr,address in changes:blob.extend(struct.pack('<HBH',cell,attr,address))
        assert len(changes)<256
        patches.append((ptr,len(changes)))
    header_base=len(blob)
    for i,f in enumerate(frames):
        blob.extend(struct.pack('<HHHBB',command_base+i*320,palette_base+i*16,patches[i][0],patches[i][1],f['lcdc']&1))
    blob.extend(bytes((-len(blob))%32));assert len(blob)<65536
    write(d/'assets.bin',blob);write(d/'attributes.bin',backgrounds[0][1])
    write(d/'config.inc',f'#define GBC_TRACE_FRAMES {len(frames)}\n#define GBC_TRACE_HEADERS {header_base}\n#define GBC_ASSET_BYTES {len(blob)}\n#define GBC_CACHE_COUNT 53\n')
    # Expected packets are independently composed from raw GBC memories above.
    expected=b''.join(bytes((mapping[f['ids'][q]]<<4)|mapping[f['ids'][q+1]] for q in range(0,23040,2)) for f in frames)
    write(d/'expected-frames.bin',expected)
    record(d/'manifest.json',dict(passed=True,scope=__doc__,rom_sha256=EXPECTED,frames=len(frames),
        source_rgb_pixels_checked=len(frames)*23040,stable_palette_identities=len(groups),sprite_patterns=len(sprites),
        asset_bytes=len(blob),sprite_base=sprite_base,command_base=command_base,palette_base=palette_base,
        patch_base=patch_base,header_base=header_base,background_patch_counts=[n for _,n in patches],sprite_origins=sprite_keys,
        source_references='VRAM addresses are captured original-ROM execution data; compressed cartridge asset offsets remain unclassified.',
        sources={str(p):digest(p) for p in (Path(__file__),ROM,start,OUT/'reference/demo-000.rgb')},
        outputs={n:digest(d/n) for n in ('assets.bin','attributes.bin','config.inc','expected-frames.bin')},native_gameplay_qualified=False))
    print('PASS:',len(frames),'source-memory frames;',len(groups),'stable colors;',len(sprites),'source sprite patterns;',len(blob),'SPI asset bytes')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--frames',type=int,default=64)
    p.add_argument('--deps',type=Path,default=DEPS);a=p.parse_args();compile_scene(a)
