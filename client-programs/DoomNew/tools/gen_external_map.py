#!/usr/bin/env python3
"""Append compact map tables to a DWS1 dependency.

Runtime access uses generated pseudo-pointers and SPI-RAM read helpers while
preserving the compact map byte layout.
"""
from __future__ import annotations
import argparse, re, struct
from pathlib import Path

NUM_RE=re.compile(r"-?(?:0x[0-9A-Fa-f]+|\d+)(?:[uUlL]+)?")


# DOOM_FAST_SEG_HOTPATH=0. First doom_nodes initializer is therefore selected.
SPECS=[
 ('doom_vertices','DoomVertex','BBB'),('doom_segs','DoomSeg','BBBB'),
 ('doom_seg_states','DoomSegState','BB'),('doom_actor_block_bits','uint8_t','B'),
 ('doom_ssectors','DoomSubsector','H'),('doom_ss_sector','uint8_t','B'),
 ('doom_sector_profile_id','uint8_t','B'),('doom_ss_profiles','DoomSubsectorProfile','bb'),
 ('doom_ss_profile_mover','uint8_t','B'),('doom_nav_offset_lo','uint8_t','B'),
 ('doom_nav_edges','DoomNavEdge','BB'),('doom_nav_ref_hi','uint8_t','B'),
 ('doom_nav_exceptions','DoomPoint20','BBB'),('doom_trigger_line_exceptions','DoomTriggerLineException','BBB'),
 ('doom_collision_edges','DoomCollisionEdge','H'),('doom_doors','DoomDoorConfig','bbb'),
 ('doom_door_triggers','DoomDoorTrigger','HB'),('doom_door_use_groups','DoomDoorGroupTrigger','HH'),
 ('doom_door_walk_groups','DoomDoorGroupTrigger','HH'),('doom_door_shoot_groups','DoomDoorGroupTrigger','HH'),
 ('doom_lifts','DoomLiftConfig','bbB'),('doom_lift_triggers','DoomLiftTrigger','HB'),
 ('doom_pickups','DoomPickup','BBBB'),('doom_pickup_ss_hi','uint8_t','B'),
 ('doom_teleports','DoomTeleportTrigger','HBBBBB'),('doom_switches','DoomSwitchMarker','HH'),
 ('doom_dm_starts','DoomDeathmatchStart','hhB'),('doom_nodes','DoomNode','BBBBB'),
 ('doom_node_dirs','DoomNodeDir','bb'),('doom_node_origin_exceptions','DoomNodeOriginException','hh'),
]
KEEP={'doom_sin_q','doom_recip_near16','doom_recip_mid8','doom_recip_far'}

def nums(s):
    out=[]
    for tok in NUM_RE.findall(s):
        tok=re.sub(r'[uUlL]+$','',tok)
        out.append(int(tok,0))
    return out

def find_arrays(text,name):
    pat=re.compile(r'static\s+const\s+([^;=]+?)\s+'+re.escape(name)+r'\s*\[([^\]]*)\]\s*PROGMEM\s*=\s*\{',re.S)
    found=[]
    for m in pat.finditer(text):
        start=m.start(); brace=m.end()-1; depth=0; i=brace
        while i<len(text):
            if text[i]=='{': depth+=1
            elif text[i]=='}':
                depth-=1
                if depth==0:
                    semi=text.find(';',i)
                    if semi<0: raise SystemExit(f'no semicolon after {name}')
                    found.append((start,semi+1,m.group(1).strip(),text[brace+1:i]))
                    break
            i+=1
    return found

def pack_body(body,fmt,name):
    fields=len(fmt)
    vals=nums(body)
    if len(vals)%fields:
        raise SystemExit(f'{name}: {len(vals)} values not divisible by {fields} fields ({fmt})')
    b=bytearray()
    st=struct.Struct('<'+fmt)
    for i in range(0,len(vals),fields):
        row=vals[i:i+fields]
        # struct.pack already range-checks signed values; normalize unsigned.
        norm=[]
        for ch,v in zip(fmt,row):
            if ch=='B': v &= 0xff
            elif ch=='H': v &= 0xffff
            norm.append(v)
        b += st.pack(*norm)
    return bytes(b),len(vals)//fields

def strip_arrays(text,names):
    spans=[]
    for name in names:
        for a,b,_,_ in find_arrays(text,name): spans.append((a,b,name))
    spans.sort(reverse=True)
    for a,b,_ in spans: text=text[:a]+text[b:]
    return text

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--input',type=Path,required=True)
    ap.add_argument('--support-input',type=Path,required=True)
    ap.add_argument('--output-header',type=Path,required=True)
    ap.add_argument('--output-support',type=Path,required=True)
    a=ap.parse_args()
    text=a.input.read_text(); support=a.support_input.read_bytes()
    if support[:4]!=b'DWS1': raise SystemExit('support input is not DWS1')
    records=[]; blob=bytearray(b'DWM1\x01\x00\x00\x00') # magic/version/reserved
    offsets={}
    for name,typ,fmt in SPECS:
        arrs=find_arrays(text,name)
        if not arrs: raise SystemExit(f'missing {name}')
        # doom_nodes occurs twice; first is compact active layout.
        _,_,actual_type,body=arrs[0]
        raw,count=pack_body(body,fmt,name)
        offsets[name]=len(blob)
        blob += raw
        records.append((name,typ,fmt,count,len(raw),offsets[name]))
    # Fill payload size after fixed 8-byte header.
    struct.pack_into('<H',blob,6,len(blob)-8)
    base=len(support); final=support+blob
    if len(final)>65535:
        raise SystemExit(f'combined dependency {len(final)} exceeds one 64K SPI bank')
    # Remove all map-specific arrays, including both conditional node variants.
    stripped=strip_arrays(text,[x[0] for x in SPECS])
    marker='static const uint8_t doom_sin_q'
    pos=stripped.find(marker)
    if pos<0: raise SystemExit('could not locate retained generic math tables')
    defs=[]
    defs.append('\n/* map-specific tables live in the appended dependency/SPI RAM. */')
    defs.append('#define DOOM_EXTERNAL_MAP_AVAILABLE 1')
    defs.append('#define DOOM_EXT_VBASE 0x2000u')
    defs.append(f'#define DOOM_EXTERNAL_MAP_OFS {base}u')
    defs.append(f'#define DOOM_EXTERNAL_MAP_BYTES {len(blob)}u')
    defs.append(f'#define DOOM_EXTERNAL_MAP_SUPPORT_SIZE {len(final)}u')
    for name,typ,fmt,count,nbytes,ofs in records:
        macro='DOOM_EXT_'+name[5:].upper()+'_OFS'
        defs.append(f'#define {macro} {ofs}u')
        defs.append(f'#define {name} ((const {typ} *)(uintptr_t)(DOOM_EXT_VBASE + {macro}))')
    defs.append('')
    stripped=stripped[:pos]+'\n'.join(defs)+'\n'+stripped[pos:]
    # Clearly mark generated external variant.
    stripped=stripped.replace('/* AUTO-GENERATED compact map', '/* AUTO-GENERATED EXTERNAL compact map',1)
    a.output_header.parent.mkdir(parents=True,exist_ok=True)
    a.output_header.write_text(stripped)
    a.output_support.parent.mkdir(parents=True,exist_ok=True)
    a.output_support.write_bytes(final)
    print(f'{a.input.name}: external map {len(blob)} bytes; support/PVS {base}; total {len(final)}')
    for n,t,f,c,nb,o in records:
        print(f'  {n}: {c} x {struct.calcsize("<"+f)} = {nb} @ +{o}')
if __name__=='__main__': main()
