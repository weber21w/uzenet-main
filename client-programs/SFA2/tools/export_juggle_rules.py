"""Recover ordinary Ryu/Ken collision allowances and contact limits."""
import ast,csv,hashlib,json,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/recovered-combat'
rom=(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
def w(r,p):return int.from_bytes(r[p:p+2],'little')
normal=json.loads((OUT/'normals-recovery.json').read_text())
text=(ROOT/'fifo_display/normals_data.h').read_text().split('normal_shapes[] NORMAL_STORAGE={')[1].split('};')[0]
shapes=[ast.literal_eval(l.rstrip(',').replace('{','[').replace('}',']')) for l in text.splitlines() if l.strip()]
imptext=(ROOT/'fifo_display/impact_data.h').read_text().split('normal_impacts[35] NORMAL_STORAGE = {')[1].split('};')[0]
impacts=[list(map(int,re.findall(r'\d+',l))) for l in imptext.splitlines() if l.strip()]
capacities=[0]*len(shapes);limits=[0]*len(shapes);evidence=[];vectors=[]
for name,f in normal['fighters'].items():
    ram=(ROOT/f'build/reference-timing/normals-{name}/002400.wram').read_bytes();base=w(ram,0x7dc)
    for desc,shape in f['shapes'].items():
        raw=bytes.fromhex(shape['raw']);idx=shapes.index([shape['boxes'],shape['mask']])
        if not raw[3]:continue
        capacities[idx]=raw[11];a=ram[base+raw[3]*28:][:28]
        v=[rom[0x1fa0f8+a[4]*32+16],a[10],a[11],a[13]&31,a[5]&15,a[9],a[14]&127,a[8]]
        limits[idx]=a[20];evidence.append([name,desc,raw.hex(),a.hex()])
        for launches in range(5):
            for contacts in range(5):vectors.append([idx,idx,launches,contacts,int(raw[11]>=launches and a[20]>=contacts)])
# Existing ordinary ground specials have zero launch allowance. Check every
# active descriptor, rather than generalizing that to supers/custom combos.
for name in ('ryu','ken'):
    for folder in (ROOT/f'build/reference-timing/motions-{name}',ROOT/f'build/reference-timing/specials-{name}-0'):
        ram=(folder/'initial.wram').read_bytes()
        for row in csv.reader((folder/'motion-steps.csv').open()):
            r=bytes.fromhex(row[2]);d=ram[w(r,28):][:16]
            if d[3]:assert d[11]==0
    for row in csv.reader((ROOT/f'build/reference-timing/specials-{name}-0/projectiles.csv').open()):
        obj=bytes.fromhex(row[3]);assert rom[0x50000+w(obj,0x1a)+4]>>4==0
header=['/* C0:A1B0/A207, C0:AED0: unsigned >= gates. */','#ifndef SFA2_JUGGLE_DATA_H','#define SFA2_JUGGLE_DATA_H','#include "normal_impact.h"']
for n,v in [('normal_juggle',capacities),('normal_contact_limits',limits)]:header.append('static const uint8_t '+n+'[] NORMAL_STORAGE={'+','.join(map(str,v))+'};')
header+=['#endif'];(ROOT/'fifo_display/juggle_data.h').write_text('\n'.join(header)+'\n')
(OUT/'juggle-vectors.txt').write_text('\n'.join(' '.join(map(str,v)) for v in vectors)+'\n')
(OUT/'juggle-recovery.json').write_text(json.dumps(dict(passed=True,normal_juggle=capacities,normal_contact_limits=limits,evidence=evidence,vectors=len(vectors),rom_sha256=hashlib.sha256(rom).hexdigest(),source_addresses={'melee_launch_gate':'C0:A1B0-A1BE','melee_contact_gate':'C0:A207-A210','projectile_launch_gate':'C0:AED0-AEDB / FE:FDD0-FDFD','launch_increment':'C1:DB4F-DB53','contact_increment':'C0:A414-A429','block_contact_reset':'C0:A567','move_contact_reset':'C1:136C-137C','ground_reset':'C1:C221-C25A / DF92-DFA1'},scope='Ordinary Ryu/Ken moves; custom combo, supers, throws and other characters excluded.'),indent=2)+'\n')
print('Juggle boundary vectors:',len(vectors),'capacities:',sorted(set(capacities)))
