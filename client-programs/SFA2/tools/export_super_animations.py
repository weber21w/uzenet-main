"""Recover super animation, combat records, and independent recoil direction flags."""
import csv,json,struct,hashlib
from collections import Counter,defaultdict
from pathlib import Path
import numpy as np
from PIL import Image
from graphics import sprite_canvas
from export_special_impacts import impact
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/recovered-combat'
def word(r,p):return int.from_bytes(r[p:p+2],'little')
def key(im):
 a=np.array(im);mask=a[:,:,3]>0
 return im.size,mask.tobytes(),a[mask,:3].tobytes()
def main():
 records=[];profiles=[];anchors={};evidence={};summaries=[];combat=[]
 known_anchors={}
 for file in ['normal-anchors','motion-anchors','air-anchors','idle-anchors','reaction-anchors']:
  known_anchors.update(json.loads((OUT/(file+'.json')).read_text()))
 prior=json.loads((OUT/'super-animations.json').read_text()) if (OUT/'super-animations.json').exists() else {}
 if (OUT/'super-anchors.json').exists():
  for k,v in json.loads((OUT/'super-anchors.json').read_text()).items():known_anchors.setdefault(k,v)
 for name in ('ryu','ken'):
  folder=ROOT/f'build/reference-timing/supers-{name}';library=ROOT/f'build/extracted/{name}'
  rows=list(csv.reader((folder/'motion-steps.csv').open()))
  active={int(r[0]) for r in csv.reader((folder/'motion-frames.csv').open())}
  ram_blob=(folder/'special-steps.bin').read_bytes()
  ram={struct.unpack_from('<I',ram_blob,o)[0]:ram_blob[o+4:o+8196] for o in range(0,len(ram_blob),8196)}
  selected_ticks=[[int(r[0]) for r in rows if 2400+k*360<=int(r[0])<2760+k*360 and int(r[0]) in active and bytes.fromhex(r[2])[6]==16] for k in range(6)]
  selected=[[bytes.fromhex(r[2]) for r in rows if 2400+k*360<=int(r[0])<2760+k*360 and int(r[0]) in active and bytes.fromhex(r[2])[6]==16] for k in range(6)]
  assert all(selected)
  initial=(folder/'initial.wram').read_bytes()
  attacks={int(r[0]):(bytes.fromhex(r[1]),bytes.fromhex(r[2])) for r in csv.reader((folder/'special-attacks.csv').open())}
  needed={(r[0x21],r[0x13]) for seq in selected for r in seq}
  poses=json.loads((library/'poses.json').read_text());images={key(Image.open(library/f'pose-{p["id"]:03}.png').convert('RGBA')):p['id'] for p in reversed(poses)}
  paths=sorted({ROOT/v['capture'] for k,v in prior.get('evidence',{}).items() if k.startswith(name+'/')}) if prior else sorted(folder.glob('*.json'))
  candidates=defaultdict(Counter);examples={};previous=None
  for path in paths:
   o=json.loads(path.read_text())['draw_origins'][0];stable=o[2:]==previous;previous=o[2:]
   if tuple(o[2:]) not in needed or not stable:continue
   im=sprite_canvas(path.with_suffix(''),{6});bbox=im.getbbox()
   if not bbox:continue
   im=im.crop(bbox);k=key(im);candidates[tuple(o[2:])][k]+=1;examples[(tuple(o[2:]),k)]=(path,im,bbox,o)
  # One-update transition poses have no second settled field. Retain their
  # actual captured presentation, with this limitation recorded explicitly.
  for pose in needed:
   if candidates[pose]:continue
   for path in paths:
    o=json.loads(path.read_text())['draw_origins'][0]
    if tuple(o[2:])!=pose:continue
    im=sprite_canvas(path.with_suffix(''),{6});bbox=im.getbbox()
    if not bbox:continue
    im=im.crop(bbox);k=key(im);candidates[pose][k]+=1;examples[pose,k]=(path,im,bbox,o)
  mapping={}
  for pose in sorted(needed):
   assert candidates[pose],(name,pose)
   k=candidates[pose].most_common(1)[0][0];path,im,bbox,o=examples[pose,k]
   anchor=dict(dx=bbox[0]-o[0],dy=bbox[1]-o[1])
   matches=[q['id'] for q in poses if known_anchors.get(f'{name}/{q["id"]}')==anchor and key(Image.open(library/f'pose-{q["id"]:03}.png').convert('RGBA'))==k]
   idx=matches[0] if matches else None
   if idx is None:
    idx=len(poses);assert idx<256
    im.save(library/f'pose-{idx:03}.png');images[k]=idx
    known_anchors[f'{name}/{idx}']=anchor
    poses.append(dict(id=idx,frame=int(path.stem),scenario=0,width=im.width,height=im.height,source_capture=str(path.with_suffix('')),source_original_pose=pose))
   mapping[pose]=idx;anchors[f'{name}/{idx}']=dict(dx=bbox[0]-o[0],dy=bbox[1]-o[1])
   evidence[f'{name}/{pose}']=dict(library_pose=idx,capture=str(path.relative_to(ROOT)))
  (library/'poses.json').write_text(json.dumps(poses,indent=2)+'\n')
  shots=list(csv.reader((folder/'projectiles.csv').open())) if name=='ryu' else []
  for phase,seq in enumerate(selected):
   first=len(records);origin=word(seq[0],9);previous_x=0
   release=next((int(r[0]) for r in shots if (int(r[0])-2400)//360==phase),None) if name=='ryu' and phase<3 else None
   release_tick=next((t for t in selected_ticks[phase] if release is not None and t>=release),None)
   for tick,r in zip(selected_ticks[phase],seq):
    x=round((word(r,9)-origin)*25/32);dx=x-previous_x;previous_x=x
    lift=max(0,round((word(r,0x4c)-word(r,12))*5/7))
    assert -128<=dx<128 and 0<=lift<128,(name,phase,dx,lift)
    desc,raw=attacks[tick];boxes=[];bank=(r[0xee]-126)*65536
    for slot in range(4):
     ptr=bank+word(r,0xd6+slot*2)+desc[slot]*(28 if slot==3 else 4)
     boxes.append(list(struct.unpack('bbbB',raw[:4] if slot==3 and raw else initial[ptr:ptr+4])) if desc[slot] else [0,0,0,0])
    # The runtime facing stays fixed during a spin. Normalize source-local
    # box offsets when the original animation flips the fighter object.
    if bool(r[0x13]&64)!=bool(seq[0][0x13]&64):
     for box in boxes:box[0]=-box[0]
    v=impact(raw) if raw else [0]*13
    entry=[sum(1<<n for n in range(4) if desc[n]),boxes,v,desc[11]]
    if entry not in combat:combat.append(entry)
    assert len(combat)<256
    records.append([mapping[r[0x21],r[0x13]],lift,dx,int(bool(ram[tick][0x1d7f]))|(2 if tick==release_tick else 0)|(8 if raw and raw[7]&128 else 4 if raw and bool((r[0x13]^raw[7]^seq[0][0x13])&64) else 0),combat.index(entry)])
   profiles.append([first,len(seq)])
   summaries.append(dict(fighter=name,move=phase//3,level=phase%3+1,updates=len(seq),poses=len(set(r[0x21] for r in seq))))
 blob=b''.join(struct.pack('<BBbBB',*r) for r in records)
 (OUT/'super-frames.bin').write_bytes(blob)
 combat_blob=b''.join(b''.join(struct.pack('<bbbB',*b) for b in boxes)+bytes([mask]+v[:8]+[v[12]]+v[8:12]+[juggle]) for mask,boxes,v,juggle in combat)
 (OUT/'super-combat.bin').write_bytes(combat_blob)
 proof={}
 for name in ('ryu','ken'):
  for file in ('motion-steps.csv','motion-frames.csv','special-steps.bin','projectiles.csv','special-attacks.csv','initial.wram'):
   path=ROOT/f'build/reference-timing/supers-{name}/{file}'
   if not path.exists():continue
   proof[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
 for item in evidence.values():
  base=ROOT/item['capture']
  for suffix in ('.json','.vram','.oam','.cgram'):
   path=base.with_suffix(suffix);proof[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
 (OUT/'super-animations.json').write_text(json.dumps(dict(profiles=profiles,frames=records,combat=combat,summary=summaries,evidence=evidence,source_sha256=proof,limitations=['Character animation, movement, Ryu projectile release and WRAM $1D7F pause flags are captured. Super projectile cadence/clashes/art remain provisional. Melee shapes, impacts, contact IDs and juggle allowances are captured; victim recoil, launch 1, and reaction 11 landing roll are verified separately by export_super_victims.py.','One-update transition poses use their actual presented capture rather than an independently settled graphic; below-ground rounding is clamped to the floor.']),indent=2)+'\n')
 (OUT/'super-anchors.json').write_text(json.dumps(anchors,indent=2)+'\n')
 header=['/* Generated by export_super_animations.py. */','#ifndef SFA2_SUPER_DATA_H','#define SFA2_SUPER_DATA_H','#include "special_moves.h"','typedef struct {uint16_t first;uint8_t count;} SuperProfile;','typedef struct {uint8_t pose,lift;int8_t dx;uint8_t flags,combat;} SuperFrame;']
 header+=['typedef struct {NormalShape shape;SpecialImpact impact;uint8_t juggle;} SuperCombat;','static const SuperProfile super_profiles[12] NORMAL_STORAGE={'+','.join('{%d,%d}'%tuple(r) for r in profiles)+'};','#ifndef __AVR__','static const SuperFrame super_frames[] = {'+','.join('{'+','.join(map(str,r))+'}' for r in records)+'};','static const SuperCombat super_combat_data[] = {'+','.join('{{{'+','.join('{'+','.join(map(str,b))+'}' for b in boxes)+'},'+str(mask)+'},{{'+','.join(map(str,v[:8]+[v[12]]))+'},'+','.join(map(str,v[8:12]))+'},'+str(juggle)+'}' for mask,boxes,v,juggle in combat)+'};','#endif','#endif']
 (ROOT/'fifo_display/super_data.h').write_text('\n'.join(header)+'\n')
 count=len(json.loads((ROOT/'build/extracted/ryu/poses.json').read_text()))
 (ROOT/'fifo_display/pose_counts.h').write_text(f'#ifndef SFA2_POSE_COUNTS_H\n#define SFA2_POSE_COUNTS_H\n#define G_RYU_POSES {count}\n#define G_KEN_POSES {len(json.loads((ROOT/"build/extracted/ken/poses.json").read_text()))}\n#endif\n')
 print(json.dumps(summaries,indent=2));print('SPI animation bytes',len(blob))
if __name__=='__main__':main()
