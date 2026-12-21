#!/usr/bin/env python3
"""Convert selected CC0 Lix tutorial levels to compact MegaLemmings masks.

Usage:
  python3 tools/convert_lix_levels.py /path/to/LixD-master levels_data.c

The generated data deliberately preserves gameplay geometry and steel, not the
original high-resolution art. MegaLemmings renders the masks with its own 16-color
palette at load time. This keeps several levels small enough to embed in ROM.
"""
from pathlib import Path
from PIL import Image
import argparse,re

WORLD_W=608
WORLD_H=200
MAGENTA=(255,0,255)
SKILLS=['CLIMBER','FLOATER','BOMBER','BLOCKER','BUILDER','BASHER','MINER','DIGGER']
SELECTED=[
    ('levels/tutorial/basic/bashers.txt', 4, 9),
    ('levels/tutorial/basic/builders.txt', 5, 15),
    ('levels/tutorial/basic/climbers-floaters.txt', 2, 14),
]

def parse_level(path):
    props={}; terrain=[]; hatches=[]; goals=[]
    for line in path.read_text(errors='replace').splitlines():
        if line.startswith('$ENGLISH '): props['title']=line[9:].strip()
        elif line.startswith('$AUTHOR '): props['author']=line[8:].strip()
        elif line.startswith('#'):
            parts=line[1:].split()
            if len(parts)>=2:
                try: props[parts[0]]=int(parts[1])
                except ValueError: pass
        elif line.startswith(':'):
            m=re.match(r':([^:]+):\s+(-?\d+)\s+(-?\d+)(?:\s+(\S+))?',line)
            if not m: continue
            item=(m.group(1),int(m.group(2)),int(m.group(3)),m.group(4) or '')
            name=item[0]
            if name.endswith('.H'): hatches.append(item)
            elif name.endswith('.G'): goals.append(item)
            elif name.endswith(('.T','.W','.F')): pass # hazards not in Pass 5 physics
            elif name.startswith('Group-'):
                raise RuntimeError(f'{path}: tile groups are not supported by this small converter')
            else: terrain.append(item)
    return props,terrain,hatches,goals

def opaque_mask(root,name,mods):
    im=Image.open(root/'images'/(name+'.png')).convert('RGB')
    mask=Image.new('1',im.size)
    src=im.load(); dst=mask.load()
    for y in range(im.height):
        for x in range(im.width): dst[x,y]=(src[x,y] != MAGENTA)
    if 'f' in mods: mask=mask.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
    rot=mods.count('r') & 3
    if rot: mask=mask.rotate(-90*rot,expand=True)
    return mask

def frame_size(im):
    im=im.convert('RGB'); p=im.load(); xmax,ymax=im.size
    if xmax<=1 or ymax<=1: return xmax,ymax
    c=p[0,0]
    if p[0,1]!=c or p[1,0]!=c or p[1,1]==c: return xmax,ymax
    xl=xmax
    for x in range(2,xmax):
        if p[x,1]==c: xl=x-1; break
    yl=ymax
    for y in range(2,ymax):
        if p[1,y]==c: yl=y-1; break
    xf=max(1,(xmax-1)//(xl+1)); yf=max(1,(ymax-1)//(yl+1))
    return (xl,yl) if xf>1 or yf>1 else (xmax,ymax)

def gadget_trigger(root,item,is_goal,scale):
    if not item: return 0,0,1
    name,x,y,mods=item[0]
    im=Image.open(root/'images'/(name+'.png')).convert('RGB')
    fw,fh=frame_size(im)
    tx=fw//2
    ty=fh-2 if is_goal else max(20,fh-24)
    txt=root/'images'/(name+'.txt')
    if txt.exists():
        for line in txt.read_text(errors='replace').splitlines():
            s=line.split()
            if len(s)<2: continue
            try: v=int(s[1])
            except ValueError: continue
            if s[0]=='#TRIGGER_AREA_POSITION_FROM_CENTER_X': tx=fw//2+v
            elif s[0]=='#TRIGGER_AREA_POSITION_FROM_BOTTOM_Y': ty=fh-2+v
            elif s[0]=='#TRIGGER_AREA_ABSOLUTE_X': tx=v
            elif s[0]=='#TRIGGER_AREA_ABSOLUTE_Y': ty=v
    return round((x+tx)*scale),round((y+ty)*scale),(-1 if 'r' in mods else 1)

def render_masks(root,path):
    props,placements,hatches,goals=parse_level(path)
    sw,sh=props['SIZE_X'],props['SIZE_Y']
    solid=Image.new('1',(sw,sh),0); steel=Image.new('1',(sw,sh),0)
    for name,x,y,mods in placements:
        mask=opaque_mask(root,name,mods)
        if 'd' in mods:
            tmp=Image.new('1',(sw,sh),0); tmp.paste(mask,(x,y),mask)
            solid=Image.frombytes('1',solid.size,bytes(a & (~b & 255) for a,b in zip(solid.tobytes(),tmp.tobytes())))
            steel=Image.frombytes('1',steel.size,bytes(a & (~b & 255) for a,b in zip(steel.tobytes(),tmp.tobytes())))
        else:
            solid.paste(1,(x,y),mask)
            if '.S' in name: steel.paste(1,(x,y),mask)
    scale=min(0.5,WORLD_W/sw,WORLD_H/sh)
    tw=max(1,round(sw*scale)); th=max(1,round(sh*scale))
    solid=solid.convert('L').resize((tw,th),Image.Resampling.BOX).point(lambda v:255 if v>=32 else 0).convert('1')
    steel=steel.convert('L').resize((tw,th),Image.Resampling.BOX).point(lambda v:255 if v>=32 else 0).convert('1')
    so=Image.new('1',(WORLD_W,WORLD_H),0); st=Image.new('1',(WORLD_W,WORLD_H),0)
    so.paste(solid,(0,0)); st.paste(steel,(0,0))
    hatch=gadget_trigger(root,hatches,False,scale)
    goal=gadget_trigger(root,goals,True,scale)
    return props,so,st,tw,th,hatch,goal

def row_bytes(im): return im.tobytes() # WORLD_W divisible by 8

def col_bytes(im):
    p=im.load(); out=bytearray(); colbytes=(WORLD_H+7)//8
    for x in range(WORLD_W):
        for by in range(colbytes):
            v=0
            for bit in range(8):
                y=by*8+bit
                if y<WORLD_H and p[x,y]: v |= 0x80>>bit
            out.append(v)
    return bytes(out)

def packbits(raw):
    out=bytearray(); i=0
    while i<len(raw):
        run=1
        while i+run<len(raw) and raw[i+run]==raw[i] and run<128: run+=1
        if run>=3:
            out.extend((127+run,raw[i])); i+=run; continue
        start=i; i+=run
        while i<len(raw) and i-start<128:
            run=1
            while i+run<len(raw) and raw[i+run]==raw[i] and run<128: run+=1
            if run>=3: break
            i+=run
        n=i-start; out.append(n-1); out.extend(raw[start:i])
    return bytes(out)

def c_array(name,data):
    lines=[f'static const u8 PROGMEM {name}[{len(data)}]={{']
    for i in range(0,len(data),16):
        lines.append('    '+','.join(f'0x{b:02x}' for b in data[i:i+16])+',')
    lines.append('};')
    return '\n'.join(lines)

def esc_fixed(s,n):
    s=''.join(ch if 32<=ord(ch)<127 else '?' for ch in s)[:n-1]
    return s.replace('\\','\\\\').replace('"','\\"')

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('lix_root',type=Path); ap.add_argument('output',type=Path)
    a=ap.parse_args(); root=a.lix_root
    records=[]; arrays=[]
    for idx,(rel,base,accent) in enumerate(SELECTED):
        props,solid,steel,w,h,hatch,goal=render_masks(root,root/rel)
        streams=[packbits(row_bytes(solid)),packbits(row_bytes(steel)),packbits(col_bytes(solid)),packbits(col_bytes(steel))]
        tags=['rowsolid','rowsteel','colsolid','colsteel']
        for tag,data in zip(tags,streams): arrays.append(c_array(f'lev{idx}_{tag}',data))
        skill=[0]*8
        mapping={'CLIMBER':0,'FLOATER':1,'EXPLODER':2,'EXPLODER2':2,'BLOCKER':3,'BUILDER':4,'BASHER':5,'MINER':6,'DIGGER':7}
        for k,si in mapping.items():
            if k in props and props[k]>0: skill[si]=min(255,props[k])
        hx,hy,hdir=hatch; gx,gy,_=goal
        records.append(dict(title=props.get('title','UNTITLED'),author=props.get('author','Lix'),w=w,h=h,initial=min(60,props.get('INITIAL',10)),required=min(60,props.get('REQUIRED',1)),release=max(1,min(96,props.get('SPAWN_INTERVAL',10))),skill=skill,hx=hx,hy=hy,hdir=hdir,gx=gx,gy=gy,base=base,accent=accent,lens=list(map(len,streams))))
    out=[]
    out.append('/* Generated from CC0 Lix tutorial levels. See docs/LIX_LEVELS.md. */')
    out.append('#include <string.h>\n#include "levels.h"')
    out.append('#ifndef MEGALEMMINGS_HOST\n#include <avr/pgmspace.h>\n#else\n#ifndef PROGMEM\n#define PROGMEM\n#endif\n#define memcpy_P memcpy\n#endif')
    out.extend(arrays)
    out.append('static const LevelMeta PROGMEM level_meta[MEGALEMMINGS_LEVEL_COUNT]={')
    for r in records:
        sk=','.join(map(str,r['skill']))
        out.append('    {"%s","%s",%d,%d,%d,%d,%d,{%s},%d,%d,%d,%d,%d,%d,%d},' % (esc_fixed(r['title'],24),esc_fixed(r['author'],16),r['w'],r['h'],r['initial'],r['required'],r['release'],sk,r['hx'],r['hy'],r['hdir'],r['gx'],r['gy'],r['base'],r['accent']))
    out.append('};')
    out.append('void Levels_GetMeta(u8 index,LevelMeta *out){ if(index>=MEGALEMMINGS_LEVEL_COUNT) index=0; memcpy_P(out,&level_meta[index],sizeof(*out)); }')
    out.append('const u8 *Levels_GetStream(u8 level,u8 stream,u16 *len){')
    out.append('    switch(level){')
    for i,r in enumerate(records):
        out.append(f'    case {i}: switch(stream){{')
        for j,tag in enumerate(['rowsolid','rowsteel','colsolid','colsteel']):
            out.append(f'        case {j}: *len={r["lens"][j]}; return lev{i}_{tag};')
        out.append('        default: break; } break;')
    out.append('    default: break; } *len=0; return 0;')
    out.append('}')
    a.output.write_text('\n\n'.join(out)+'\n')
    for i,r in enumerate(records): print(i,r)

if __name__=='__main__': main()
