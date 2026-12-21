"""Serialize original executed Charlie/Chun-Li records; reject missing actions/art."""
import csv,json,struct,hashlib,sys
from pathlib import Path
from export_special_impacts import impact,word,ROM
R=Path(__file__).resolve().parents[1];O=R/'build/recovered-combat'
selectors=[12,13,19,20,21,22,23,24,25,34,1,2,3,4,5,6,7,8,9,18,31]
def dataset(name,suffix,period,first):
 d=R/f'build/reference-timing/{name}{suffix}';ram=(d/'initial.wram').read_bytes()
 rows=[(int(r[0]),bytes.fromhex(r[2])) for r in csv.reader((d/'motion-steps.csv').open())]
 active={int(r[0]) for r in csv.reader((d/'motion-frames.csv').open())}
 attacks={int(r[0]):(bytes.fromhex(r[1]),bytes.fromhex(r[2])) for r in csv.reader((d/'special-attacks.csv').open())}
 if (d/'special-freeze.csv').exists():
  freeze={int(t):int(v) for t,v in csv.reader((d/'special-freeze.csv').open())}
 else:
  raw=(d/'special-steps.bin').read_bytes();freeze={struct.unpack_from('<I',raw,n)[0]:raw[n+4+0x1d7f] for n in range(0,len(raw),8196)}
 shots=list(csv.reader((d/'projectiles.csv').open())) if (d/'projectiles.csv').exists() else []
 return dict(folder=d,ram=ram,rows=rows,active=active,attacks=attacks,freeze=freeze,shots=shots,period=period,first=first)
from final_roster import ROSTER as FINAL_ROSTER
next_roster='--next' in sys.argv or '--final' in sys.argv
expanded='--expanded' in sys.argv or next_roster
roster=FINAL_ROSTER if '--final' in sys.argv else ((('dhalsim',15),) if '--dhalsim' in sys.argv else (('birdie',8),('akuma',2),('zangief',16)) if next_roster else (('gen',17),('guy',7),('dan',12),('m-bison',10)) if expanded else (('charlie',3),('chun-li',4)))
if '--fighter' in sys.argv:roster=[r for r in roster if r[0]==sys.argv[sys.argv.index('--fighter')+1]]
for name,character in roster:
 data=[dataset(name,'-normals' if next_roster else '-expanded',360,0)] if expanded else [dataset(name,'',240,0),dataset(name,'-long',360,0),dataset(name,'-charge',360,30),dataset(name,'-supers',360,42)]
 mapping={int(k):v for k,v in json.loads((O/f'{name}-pose-map.json').read_text()).items()}
 combat=[];frames=[];profiles=[];actions=[];shot_records={};captures=[];unsupported=[]
 def add_combat(b,desc,raw,ram):
  bank=(b[238]-126)*65536;boxes=[]
  for slot in range(4):
   q=bank+word(b,214+slot*2)+desc[slot]*(28 if slot==3 else 4)
   boxes.append(list(struct.unpack('bbbB',raw[:4] if slot==3 and raw else ram[q:q+4])) if desc[slot] else [0]*4)
  if not b[19]&64:
   for box in boxes:box[0]=-box[0]
  v=impact(raw) if raw else [0]*13;c=[sum(1<<n for n in range(4) if desc[n]),boxes,v,desc[11]]
  if c not in combat:combat.append(c)
  return combat.index(c)
 for phase in range(51):
  d=data[0] if expanded or phase<30 else data[1] if name=='chun-li' and phase<33 else data[2] if phase<42 else data[3]
  def belongs(t):return (t-2400)//d['period']+d['first']==phase
  seq=[(t,b) for t,b in d['rows'] if belongs(t) and t in d['active']]
  if phase==0:
   key=seq[0][1][26:32];end=next(i for i,(_,b) in enumerate(seq[1:],1) if b[26:32]==key);seq=seq[:end]
  elif phase in (1,2):
   seq=[r for r in seq if r[1][6]==4];key=seq[0][1][26:32];end=next((i for i,(_,b) in enumerate(seq[1:],1) if b[26:32]==key),len(seq));seq=seq[:end]
  elif phase==3:seq=[seq[-1]]
  else:seq=[r for r in seq if r[1][6]==(6 if phase in (4,5) or 18<=phase<30 else 10 if phase<30 else 14 if phase<42 else 16)]
  if expanded and phase>=30 and (not seq or phase>=48 or (name=='gen' and 36<=phase<42) or (name=='dan' and 39<=phase<42)):
   unsupported.append(phase);profiles.append(profiles[0][:]);actions.append(dict(gain=0,cost=255,voice=255,level=0,shot=255,contacts=1));continue
  assert seq and len(seq)<256,(name,'missing/incomplete action',phase,len(seq))
  first=len(frames);x0=word(seq[0][1],9);lastx=0
  shots=[r for r in d['shots'] if belongs(int(r[0]))]
  release=next((int(r[0]) for r in shots),None)
  release=next((t for t,b in seq if release is not None and t>=release and not d['freeze'][t]),None)
  for t,b in seq:
   x=round((word(b,9)-x0)*25/32);dx=x-lastx;lastx=x;desc,a=d['attacks'][t]
   flags=int(bool(d['freeze'][t]))|(2 if t==release else 0)|(8 if a and a[7]&128 else 4 if a and not (b[19]^a[7])&64 else 0)
   frames.append([mapping[b[33]],max(0,round((word(b,76)-word(b,12))*5/7)),dx,flags,add_combat(b,desc,a,d['ram'])])
  profiles.append([first,len(seq)])
  shot=phase-30 if 30<=phase<36 else 6+phase%3 if 42<=phase<45 else 255
  if not shots:shot=255
  if shot!=255:
   r=shots[0];a=bytes.fromhex(r[4]);b=bytes.fromhex(r[3]);v=impact(a)
   shot_records[shot]=v[:8]+[v[12]]+v[8:12]+list(struct.unpack('bbbB',a[:4]))+[word(b,50)]
  actions.append(dict(gain=phase%3 if 6<=phase<30 else 4 if 30<=phase<36 else 9 if 36<=phase<42 else 0,cost=48*(phase%3+1) if phase>=42 else 0,voice=255 if phase<30 else 8 if phase>=42 else 0 if shot!=255 else 1 if 36<=phase<39 else 2,level=1 if 15<=phase<18 else 2 if 18<=phase<30 else 0,shot=shot,contacts=1 if phase<42 else 3+phase%3))
  captures.append(dict(profile=phase,source=str(d['folder'].relative_to(R)),first_tick=seq[0][0],last_tick=seq[-1][0],updates=len(seq),release_tick=release))
 if expanded and not next_roster:
  for phase,a in enumerate(actions):
   a['voice']=255 if phase<30 or a['cost']==255 else 8 if phase>=42 else ({'gen':[255]*4,'guy':[255,255,255,2],'dan':[0,1,2,255],'m-bison':[0,255,255,255]}[name][(phase-30)//3])
 d=R/f'build/reference-timing/reactions-{name}';ram=(d/'initial.wram').read_bytes();b=ram[0x980:0xa80];bank=(b[238]-126)*65536;base=word(b,246);table=base+word(ROM,0x1f9fbc+character*2);descriptors=base+word(ROM,0x1f9f92+character*2)
 for script in selectors:
  q=base+word(ram,bank+table+script*2);seq=[]
  for _ in range(64):
   dur,flags,pose,desc=ram[bank+q:bank+q+4];q+=4;c=add_combat(b,ram[bank+descriptors+desc*16:bank+descriptors+desc*16+16],b'',ram)
   seq.extend([[mapping[pose],0,0,0,c]]*min(dur,1 if dur==255 else 64))
   if flags&128:break
  assert len(seq)<256
  profiles.append([len(frames),len(seq)]);frames.extend(seq);actions.append(dict(gain=0,cost=0,voice=255,level=0,shot=255,contacts=1))
 assert len(combat)<256,len(combat)
 blob=b''.join(struct.pack('<HB',*p) for p in profiles);frameoff=len(blob);blob+=b''.join(struct.pack('<BBbBB',*f) for f in frames);combatoff=len(blob)
 blob+=b''.join(b''.join(struct.pack('<bbbB',*box) for box in boxes)+bytes([mask]+v[:8]+[v[12]]+v[8:12]+[j]) for mask,boxes,v,j in combat);shotoff=len(blob)
 shots=[shot_records.get(i,[0]*18) for i in range(9)]
 for r in shots:blob+=bytes(r[:13])+struct.pack('<bbbBH',*r[13:])
 sources={str(p.relative_to(R)):hashlib.sha256(p.read_bytes()).hexdigest() for entry in data for p in (entry['folder']/'initial.wram',entry['folder']/'motion-steps.csv',entry['folder']/'motion-frames.csv',entry['folder']/'special-attacks.csv',entry['folder']/'special-steps.bin',entry['folder']/'special-freeze.csv',entry['folder']/'projectiles.csv') if p.exists()}
 sources[str((d/'initial.wram').relative_to(R))]=hashlib.sha256((d/'initial.wram').read_bytes()).hexdigest()
 report=dict(profiles=profiles,frames=frames,combat=combat,shots=shots,frame_offset=frameoff,combat_offset=combatoff,shot_offset=shotoff,bytes=len(blob),captures=captures,source_sha256=sources,unsupported_profiles=unsupported)
 (O/f'{name}.bin').write_bytes(blob);(O/f'{name}.json').write_text(json.dumps(report,indent=2));(R/f'assets/{name}-actions.json').write_text(json.dumps(actions,indent=2));print(name,len(frames),'updates',len(combat),'combat records',len(blob),'bytes')
