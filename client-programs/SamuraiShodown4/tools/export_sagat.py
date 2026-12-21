"""Sagat's independent SPI animation/combat bank, captured from the user's ROM."""
import csv,json,struct,hashlib
from pathlib import Path
from export_special_impacts import impact,word,ROM
R=Path(__file__).resolve().parents[1];O=R/'build/recovered-combat';D=R/'build/reference-timing/sagat'
M={int(k):v for k,v in json.loads((O/'sagat-pose-map.json').read_text()).items()}
rows=[(int(r[0]),bytes.fromhex(r[2])) for r in csv.reader((D/'motion-steps.csv').open())]
active={int(r[0]) for r in csv.reader((D/'motion-frames.csv').open())}
ram=(D/'initial.wram').read_bytes();assert ram[0x7a2]==11
raw=(D/'special-steps.bin').read_bytes();freeze={struct.unpack_from('<I',raw,n)[0]:raw[n+4+0x1d7f] for n in range(0,len(raw),8196)}
attacks={int(r[0]):(bytes.fromhex(r[1]),bytes.fromhex(r[2])) for r in csv.reader((D/'special-attacks.csv').open())}
shots=list(csv.reader((D/'projectiles.csv').open()));combat=[];frames=[];profiles=[];missing=set()
def add_combat(b,desc,raw,ram):
 bank=(b[238]-126)*65536;boxes=[]
 for slot in range(4):
  q=bank+word(b,214+slot*2)+desc[slot]*(28 if slot==3 else 4)
  boxes.append(list(struct.unpack('bbbB',raw[:4] if slot==3 and raw else ram[q:q+4])) if desc[slot] else [0]*4)
 if not b[19]&64:
  for box in boxes:box[0]=-box[0]
 v=impact(raw) if raw else [0]*13
 c=[sum(1<<n for n in range(4) if desc[n]),boxes,v,desc[11]]
 if c not in combat:combat.append(c)
 return combat.index(c)
for phase in range(51):
 seq=[(t,b) for t,b in rows if (t-2400)//240==phase and t in active]
 if phase==0:
  key=seq[0][1][26:32];end=next(i for i,(_,b) in enumerate(seq[1:],1) if b[26:32]==key);seq=seq[:end]
 elif phase in (1,2):
  seq=[r for r in seq if r[1][6]==4];key=seq[0][1][26:32];end=next((i for i,(_,b) in enumerate(seq[1:],1) if b[26:32]==key),len(seq));seq=seq[:end]
 elif phase==3:seq=[seq[-1]]
 else:seq=[(t,b) for t,b in seq if b[6]==(6 if phase in (4,5) or 18<=phase<30 else 10 if phase<30 else 14 if phase<42 else 16)]
 assert seq and len(seq)<256,(phase,len(seq))
 first=len(frames);x0=word(seq[0][1],9);lastx=0
 release=next((int(r[0]) for r in shots if (int(r[0])-2400)//240==phase),None)
 release=next((t for t,b in seq if release is not None and t>=release and not freeze[t]),None)
 for t,b in seq:
  x=round((word(b,9)-x0)*25/32);dx=x-lastx;lastx=x
  desc,a=attacks[t];c=add_combat(b,desc,a,ram)
  flags=int(bool(freeze[t]))|(2 if t==release else 0)|(8 if a and a[7]&128 else 4 if a and not (b[19]^a[7])&64 else 0)
  if b[33] not in M:missing.add(b[33])
  frames.append([M.get(b[33],0),max(0,round((word(b,76)-word(b,12))*5/7)),dx,flags,c])
 profiles.append([first,len(seq)])
# Native reaction script selectors used by the shared victim physics engine.
selectors=[12,13,19,20,21,22,23,24,25,34,1,2,3,4,5,6,7,8,9,18,31]
d=R/'build/reference-timing/reactions-sagat';rr=(d/'initial.wram').read_bytes();b=rr[0x980:0xa80];bank=(b[238]-126)*65536;base=word(b,246);table=base+word(ROM,0x1f9fbc+22);descriptors=base+word(ROM,0x1f9f92+22)
for script in selectors:
 q=base+word(rr,bank+table+script*2);seq=[]
 for _ in range(64):
  dur,flags,pose,desc=rr[bank+q:bank+q+4];q+=4
  if pose not in M:missing.add(pose)
  c=add_combat(b,rr[bank+descriptors+desc*16:bank+descriptors+desc*16+16],b'',rr)
  seq.extend([[M.get(pose,0),0,0,0,c]]*min(dur,1 if dur==255 else 64))
  if flags&128:break
 profiles.append([len(frames),len(seq)]);frames.extend(seq)
assert not missing,('Missing source poses',sorted(missing))
assert len(combat)<256,len(combat)
shot_records=[]
for phase in list(range(30,36))+list(range(42,45)):
 r=next(r for r in shots if (int(r[0])-2400)//240==phase);a=bytes.fromhex(r[4]);b=bytes.fromhex(r[3]);v=impact(a)
 shot_records.append(v[:8]+[v[12]]+v[8:12]+list(struct.unpack('bbbB',a[:4]))+[word(b,50)])
blob=b''.join(struct.pack('<HB',*p) for p in profiles);frameoff=len(blob);blob+=b''.join(struct.pack('<BBbBB',*f) for f in frames);combatoff=len(blob)
blob+=b''.join(b''.join(struct.pack('<bbbB',*b) for b in boxes)+bytes([mask]+v[:8]+[v[12]]+v[8:12]+[j]) for mask,boxes,v,j in combat)
shotoff=len(blob)
for r in shot_records:blob+=bytes(r[:13])+struct.pack('<bbbBH',*r[13:])
(O/'sagat.bin').write_bytes(blob)
report=dict(profiles=profiles,frames=frames,combat=combat,shots=shot_records,frame_offset=frameoff,combat_offset=combatoff,shot_offset=shotoff,bytes=len(blob),source_sha256={str(p.relative_to(R)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (D/'initial.wram',D/'motion-steps.csv',D/'motion-frames.csv',D/'special-attacks.csv',D/'special-steps.bin',D/'projectiles.csv',d/'initial.wram')})
(O/'sagat.json').write_text(json.dumps(report,indent=2))
# Identical byte storage in native tests; AVR uses the packed bank.
(R/'fifo_display/sagat_data.h').write_text('#ifndef __AVR__\nstatic const uint8_t sagat_data[]={'+','.join(map(str,blob))+'};\n#endif\n'+f'#define SAGAT_FRAME_OFFSET {frameoff}UL\n#define SAGAT_COMBAT_OFFSET {combatoff}UL\n#define SAGAT_SHOT_OFFSET {shotoff}UL\n')
print('Sagat',len(profiles),'profiles',len(frames),'frames',len(combat),'combat records',len(blob),'SPI bytes')

