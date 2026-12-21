"""Append executed special/super timelines and boxes to the three fighter banks."""
import csv,json,struct,shutil,hashlib,sys
from next_special_data import R,load,special_rows,word
from export_special_impacts import impact
O=R/'build/recovered-combat';backup=R/'build/before-next-specials'
from final_roster import ROSTER as FINAL_ROSTER
names=tuple(n for n,_ in FINAL_ROSTER) if '--final' in sys.argv else ('dhalsim',) if '--dhalsim' in sys.argv else ('birdie','akuma','zangief')
if '--fighter' in sys.argv:names=[n for n in names if n==sys.argv[sys.argv.index('--fighter')+1]]
for name in names:
 for ext in ('json','bin'):
  p=backup/f'{name}.{ext}'
  if not p.exists():shutil.copy2(O/f'{name}.{ext}',p)
 a0=backup/f'{name}-actions.json'
 if not a0.exists():shutil.copy2(R/f'assets/{name}-actions.json',a0)
 data=json.loads((backup/f'{name}.json').read_text());actions=json.loads(a0.read_text())
 profiles=data['profiles'];frames=data['frames'];combat=data['combat']
 profiles.extend([profiles[0][:] for _ in range(96-len(profiles))])
 actions.extend(dict(gain=0,cost=255,voice=255,level=0,shot=255,contacts=1) for _ in range(96-len(actions)))
 mapping={int(k):v for k,v in json.loads((O/f'{name}-pose-map.json').read_text()).items()}
 cases=load(R/f'build/reference-timing/{name}-specials-whiff')
 if name=='adon':
  for c in load(R/'build/reference-timing/adon-endings-whiff'):
   if c['strength']==2 and c['name'] in ('varied-p','varied-k'):
    c['profile']=72+(c['name']=='varied-k');c['continuation_state']=12;cases.append(c)
 if name=='rolento':cases+=load(R/'build/reference-timing/rolento-followups')+load(R/'build/reference-timing/rolento-patriot-chain')
 if name=='sakura':
  for c in load(R/'build/reference-timing/sakura-charge-details'):
   if c['name'] not in ('charge-1','charge-3'):continue
   c['profile']=(72 if c['name']=='charge-1' else 75)+c['strength']
   c['continuation_skip']=16 if c['name']=='charge-1' else 28
   cases.append(c)
 if name=='birdie':
  cases=[c for c in cases if c['profile'] not in (33,34,35)]+load(R/'build/reference-timing/birdie-command-details')[:4]
 if name=='akuma':
  for c in load(R/'build/reference-timing/akuma-branch-probes'):
   if c['name'] not in ('hyakki-2-20','hyakki-1-20'):continue
   c['profile']=(90 if c['name']=='hyakki-2-20' else 93)+c['strength'];c['continuation']=True;cases.append(c)
 shots={};evidence=[]
 for c in cases:
  phase=c['profile'];seq=special_rows(c)
  if c.get('continuation'):seq=seq[next(i for i,r in enumerate(seq) if r['a'][7] in (18,34)):]
  if 'continuation_state' in c:seq=seq[next(i for i,r in enumerate(seq) if r['a'][7]==c['continuation_state']):]
  if 'continuation_skip' in c:seq=seq[c['continuation_skip']:]
  assert seq,(name,phase,'not executed')
  assert len(seq)<65536
  folder=R/c['folder'];plan=json.loads((folder/'plan.json').read_text());case_index=next(i for i,p in enumerate(plan) if p['name']==c['name'] and p['strength']==c['strength'])
  projectile=[r for r in csv.reader((folder/'projectiles.csv').open()) if (int(r[0])-2400)//720==case_index] if (folder/'projectiles.csv').exists() else []
  release=next((int(r[0]) for r in projectile),None)
  release=next((r['t'] for r in seq if release is not None and r['t']>=release and not r['pause']),None)
  first=len(frames);x0=word(seq[0]['a'],9);lastx=0;face=bool(seq[0]['a'][19]&64);sign=1 if face else -1
  for r in seq:
   b=r['a'];desc=r['desc'];raw=r['attack'] if desc[3] else b'';bank=(b[238]-126)*65536;boxes=[]
   for slot in range(4):
    q=bank+word(b,214+slot*2)+desc[slot]*(28 if slot==3 else 4)
    boxes.append(list(struct.unpack('bbbB',raw[:4] if slot==3 and raw else c['initial'][q:q+4])) if desc[slot] else [0]*4)
   if not face:
    for box in boxes:box[0]=-box[0]
   v=impact(raw) if raw else [0]*13;record=[sum(1<<n for n in range(4) if desc[n]),boxes,v,desc[11]]
   if record not in combat:combat.append(record)
   x=round((word(b,9)-x0)*sign*25/32);dx=x-lastx;lastx=x
   flags=int(bool(r['pause']))|(2 if r['t']==release else 0)|(8 if raw and raw[7]&128 else 4 if raw and not (b[19]^raw[7])&64 else 0)
   if name=='dhalsim' and phase>=33 and projectile and r['t']>int(projectile[-1][0]):flags|=32
   if name=='akuma' and 84<=phase<=86 and b[7]==6 and b[53]&128:flags|=16
   if name=='rolento' and ((33<=phase<=35 and b[7]==2) or (36<=phase<=38 and b[7]==8) or (39<=phase<=41 and b[7]==4) or (72<=phase<=74 and b[7]==6)):flags|=16
   # C1A634/C1A66B use animation flag +1F bit 4 for the two repeat gates.
   if name=='rolento' and (30<=phase<=32 or 87<=phase<=89) and b[7] in (2,4) and b[31]&16:flags|=16
   if name=='adon' and phase==47 and b[7]==6 and b[31]&7==4 and not b[48]:flags|=16
   if name=='sodom' and 39<=phase<42 and desc[5]==4:flags|=16
   assert -128<=dx<=127,(name,phase,dx)
   frames.append([mapping[b[33]],max(0,round((word(b,76)-word(b,12))*5/7)),dx,flags,combat.index(record)])
  if name=='sakura' and (30<=phase<=32 or 72<=phase<=77):
   charge=[i for i,r in enumerate(seq) if r['a'][7]==2]
   for i in charge:frames[first+i][3]|=16
   if charge and phase<75:frames[first+charge[-1]][3]|=128
  profiles[phase]=[first,len(seq)]
  shot=255;contacts=1
  if projectile:
   shot=(phase-30 if phase<36 else phase-42+6 if 42<=phase<45 else phase-72+9 if 72<=phase<75 else phase-48+12)
   if name=='dhalsim':shot=phase-30 if phase<39 else 9+phase-42
   if name in dict(FINAL_ROSTER):shot=len(shots)
   assert 0<=shot<15
   row=projectile[0];b=bytes.fromhex(row[3]);raw=bytes.fromhex(row[4]);v=impact(raw)
   at=min(seq,key=lambda r:abs(r['t']-int(row[0])))['a'];origin=word(at,12)-word(b,12)
   shots[shot]=v[:8]+[v[12]]+v[8:12]+list(struct.unpack('bbbB',raw[:4]))+[word(b,50),struct.unpack_from('<h',b,52)[0],origin]
   contacts=b[62]+1
  grabbed=(name=='birdie' and (36<=phase<42 or 45<=phase<51)) or (name=='zangief' and (30<=phase<36 or 42<=phase<48)) or (name=='akuma' and (phase==82 or phase>=90))
  grabbed|=(name=='rose' and (33<=phase<36 or 45<=phase<48)) or (name=='sodom' and (33<=phase<39 or 45<=phase<48)) or (name=='rolento' and 42<=phase<45)
  grabbed|=name=='sodom' and 39<=phase<42
  actions[phase]=dict(gain=0 if c['super'] else 4,cost=(144 if phase==82 else 48*(c['strength']+1)) if c['super'] else 0,voice=8 if c['super'] else 0 if shot!=255 else 1 if c['name']=='shoryu' else 2 if 'tatsu' in c['name'] else 255,level=128 if grabbed else 0,shot=shot,contacts=contacts)
  if name=='sakura' and phase>=72:actions[phase].update(gain=1,voice=255)
  if name=='rolento' and 87<=phase<=92:actions[phase].update(gain=0,voice=255)
  if name=='adon' and phase>=72:actions[phase].update(gain=0,cost=0,voice=255,level=32)
  evidence.append(dict(profile=phase,name=c['name'],source=c['folder'],first_tick=seq[0]['t'],last_tick=seq[-1]['t'],updates=len(seq),release_tick=release,contacts=contacts))
 assert len(combat)<256,(name,len(combat))
 blob=b''.join(struct.pack('<HH',*p) for p in profiles);fo=len(blob);blob+=b''.join(struct.pack('<BBbBB',*f) for f in frames);co=len(blob)
 blob+=b''.join(b''.join(struct.pack('<bbbB',*box) for box in boxes)+bytes([mask]+v[:8]+[v[12]]+v[8:12]+[j]) for mask,boxes,v,j in combat);so=len(blob)
 for i in range(15):
  s=shots.get(i,[0]*20);blob+=bytes(s[:13])+struct.pack('<bbbBHhH',*s[13:19],s[19]&65535)
 data.update(profiles=profiles,frames=frames,combat=combat,frame_offset=fo,combat_offset=co,shot_offset=so,shot_record_bytes=23,bytes=len(blob),special_captures=evidence,unsupported_profiles=[i for i,a in enumerate(actions) if a['cost']==255])
 data['source_sha256'].update({str((R/c['folder']/f).relative_to(R)):hashlib.sha256((R/c['folder']/f).read_bytes()).hexdigest() for c in cases for f in ('compact-steps.bin','initial.wram','plan.json')})
 (O/f'{name}.bin').write_bytes(blob);(O/f'{name}.json').write_text(json.dumps(data,indent=2));(R/f'assets/{name}-actions.json').write_text(json.dumps(actions,indent=2))
 print(name,len(evidence),'special profiles',len(frames),'updates',len(combat),'shapes',len(blob),'bytes')
