"""Export per-update Yoga projectile collision data and target-relative teleport flags."""
import csv,hashlib,json,struct
from next_special_data import R,load,special_rows,word
from export_special_impacts import impact
O=R/'build/recovered-combat';d=O/'dhalsim.json';data=json.loads(d.read_text())
base_frames=data.setdefault('dhalsim_behavior_base_frames',len(data['frames']))
data['frames']=data['frames'][:base_frames]
cases=load(R/'build/reference-timing/dhalsim-specials-whiff')
rows=list(csv.reader((R/'build/reference-timing/dhalsim-specials-whiff/projectiles.csv').open()))
rom=(R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
offsets=struct.unpack_from('<4h',rom,0x1fd58d)
assert offsets==(-74,-160,74,149)
evidence=[]
for c,index in zip(cases[-4:],(0,2,1,3)):
 first,count=data['profiles'][c['profile']];seq=special_rows(c)
 for age in range(count):
  f=data['frames'][first+age];f[2]=round(-offsets[index]*25/32) if age==0 else 0
  # Move start, invisible travel, reappearance and target-facing update.
  f[3]|=64 if 23<=age<=38 else 128 if age==39 else 0
 evidence.append(dict(profile=c['profile'],target_offset_original=-offsets[index],latch_update=1,travel_updates=[25,39],face_update=40))
# A hit/block consumes Flame's object. Its short disappearance then releases
# the caster, rather than forcing the complete whiff hold at every strength.
near=load(R/'build/reference-timing/dhalsim-behavior-near')
near_shots=list(csv.reader((R/'build/reference-timing/dhalsim-behavior-near/projectiles.csv').open()))
mapping={int(k):v for k,v in json.loads((O/'dhalsim-pose-map.json').read_text()).items()}
for n in range(3,6):
 c=near[n];seq=special_rows(c);tick=next(int(r[0]) for r in near_shots if (int(r[0])-2400)//720==n)
 release=next(i for i,r in enumerate(seq) if r['t']>=tick and not r['pause'])
 tail=seq[release+1:];assert len(tail)==14
 first=len(data['frames'])
 for r in tail:
  b,desc=r['a'],r['desc'];assert not desc[3]
  boxes=[];bank=(b[238]-126)*65536
  for slot in range(4):
   q=bank+word(b,214+slot*2)+desc[slot]*4
   boxes.append(list(struct.unpack('bbbB',c['initial'][q:q+4])) if desc[slot] else [0]*4)
  record=[sum(1<<k for k in range(4) if desc[k]),boxes,[0]*13,desc[11]]
  assert record in data['combat']
  data['frames'].append([mapping[b[33]],0,0,0,data['combat'].index(record)])
 data['profiles'][79+n]=[first,len(tail)]
 evidence.append(dict(profile=79+n,connected_flame_recovery=len(tail),source=c['folder']))
blob=bytearray(b''.join(struct.pack('<HH',*p) for p in data['profiles']))
blob+=b''.join(struct.pack('<BBbBB',*f) for f in data['frames']);data['combat_offset']=len(blob)
blob+=b''.join(b''.join(struct.pack('<bbbB',*box) for box in boxes)+bytes([mask]+v[:8]+[v[12]]+v[8:12]+[j]) for mask,boxes,v,j in data['combat']);data['shot_offset']=len(blob)
records=[];timelines=[]
for n,c in enumerate(cases[:9]):
 shot=[r for r in rows if (int(r[0])-2400)//720==n];seq=special_rows(c)
 indices=[];changes=[];prev=None
 for age,r in enumerate(shot):
  a=bytes.fromhex(r[3]);raw=bytes.fromhex(r[4]);v=impact(raw)
  caster=min(seq,key=lambda v:abs(v['t']-int(r[0])))['a']
  spawn=round((word(bytes.fromhex(shot[0][3]),9)-word(seq[0]['a'],9))*25/32)
  record=bytes(v[:8]+[v[12]]+v[8:12])+raw[:4]+struct.pack('<HB BH',word(a,50),spawn,len(shot),word(caster,12)-word(a,12))
  assert len(record)==23
  if record not in records:records.append(record)
  indices.append(records.index(record))
  if record!=prev:changes.append(dict(age=age,velocity=word(a,50),box=list(struct.unpack('<bbbB',raw[:4])),impact=list(record[:13])))
  prev=record
 indices.extend([indices[-1]]*(256-len(indices)));timelines.append(indices)
 evidence.append(dict(profile=c['profile'],lifetime=len(shot),spawn_x_port=spawn,changes=changes))
base=len(blob);record_base=base+9*512
blob+=b''.join(struct.pack('<H',record_base+i*23) for t in timelines for i in t)+b''.join(records)
data.update(bytes=len(blob),dhalsim_behavior=evidence,shot_timeline=True)
for name in ('projectiles.csv','compact-steps.bin','initial.wram','plan.json'):
 p=R/'build/reference-timing/dhalsim-specials-whiff'/name;data['source_sha256'][str(p.relative_to(R))]=hashlib.sha256(p.read_bytes()).hexdigest()
for label in ('near','far'):
 for name in ('projectiles.csv','compact-steps.bin','initial.wram','plan.json','executed-code.csv'):
  p=R/f'build/reference-timing/dhalsim-behavior-{label}'/name;data['source_sha256'][str(p.relative_to(R))]=hashlib.sha256(p.read_bytes()).hexdigest()
(O/'dhalsim.bin').write_bytes(blob);d.write_text(json.dumps(data,indent=2))
print('Dhalsim:',len(records),'projectile phases;',len(blob),'bytes; teleport targets',offsets)
