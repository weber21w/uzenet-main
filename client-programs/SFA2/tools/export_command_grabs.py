"""Serialize successful, executed command throws separately from their whiffs.

Timing, poses, displacement, damage and release velocity come from captures.
Acquisition windows and geometry come from instrumented original helper calls.
"""
import json,struct,csv
from next_special_data import R,load,special_rows,word

def append(blob,out):
 names=('birdie','akuma','zangief','dhalsim','adon','rose','sakura','sodom','rolento')
 directory=len(blob);blob.extend(bytes(len(names)*96));report=[];entries=[bytes(15)];frame_blocks={}
 common=json.loads((R/'build/recovered-combat/interaction-source.json').read_text())['ryu']['victim_poses']
 for identity,name in enumerate(names):
  if name in ('dhalsim','adon','sakura'):continue
  mapping={int(k):v for k,v in json.loads((R/f'build/recovered-combat/{name}-pose-map.json').read_text()).items()}
  whiffs=load(R/f'build/reference-timing/{name}-specials-whiff')
  sources=[]
  for suffix in ('specials-near','specials-corrected','specials-midhit','specials-far','specials-airhit','specials-airlate','heavy-aerial-probes','grab-entry','counter-success'):
   folder=R/f'build/reference-timing/{name}-{suffix}'
   if (folder/'compact-steps.bin').exists():sources+=load(folder)
  ranges=load(R/f'build/reference-timing/{name}-grab-ranges') if identity<3 else []
  if name=='akuma':
   for move in range(90,96):
    src=load(R/('build/reference-timing/akuma-hyakki-punch-contacts' if move<93 else 'build/reference-timing/akuma-hyakki-late-contacts'))
    strength=(move-90)%3
    if strength:src=load(R/'build/reference-timing/akuma-hyakki-strength-spaced')
    c=next(c for c in src if c['strength']==strength and c['button']==(2 if move<93 else 1) and any(r['b'][5]==6 for r in special_rows(c)));c=dict(c,profile=move)
    sources.append(c);whiffs.append(c)
  details=R/f'build/reference-timing/{name}-command-details'
  if identity>=3:details=R/f'build/reference-timing/{name}-specials-whiff'
  detailcases=load(details);checks=list(csv.reader((details/'grab-checks.csv').open())) if (details/'grab-checks.csv').exists() else []
  for whiff in whiffs:
   move=whiff['profile']
   grab=(name=='birdie' and (36<=move<42 or 45<=move<51)) or (name=='akuma' and (move==82 or move>=90)) or (name=='zangief' and (30<=move<36 or 42<=move<48)) or (name=='rose' and (33<=move<36 or 45<=move<48)) or (name=='sodom' and (33<=move<39 or 45<=move<48)) or (name=='rolento' and 42<=move<45)
   counter=name=='sodom' and 39<=move<42
   grab|=counter
   if not grab:continue
   candidates=[c for c in sources if c['profile']==move and any(r['b'][5]==6 for r in special_rows(c))]
   assert candidates,(name,move,'no successful source')
   def encode(c):
    rows=special_rows(c);start=next(i for i,r in enumerate(rows) if r['a'][182]==22) if counter else next(i for i,r in enumerate(rows) if r['b'][5]==6)
    seq=rows[start:];face=bool(seq[0]['a'][19]&64);sign=1 if face else -1
    oldx=word(seq[0]['a'],9);oldhp=word(rows[start-1]['b'],62) if start else 144
    frames=[];release=None
    for r in seq:
     a,b=r['a'],r['b'];x=word(a,9);attached=b[5]==6 or counter and a[7]==0
     flags=int(attached)|(2 if bool(a[19]&64)!=face else 0)|(4 if bool(b[19]&64)!=face else 0)|(8 if b[19]&128 else 0)|(16 if r['pause'] else 0)
     hp=word(b,62);damage=max(0,oldhp-hp);oldhp=hp
     pose=common.index(b[33]) if b[33] in common else 255
     if counter and a[7]==0:pose=255
     # Before the victim script starts, preserve this opponent's entry pose.
     assert pose!=255 or b[33] in (0,2,8,9) or not attached or counter and a[7]==0,(name,move,b[33])
     clamp=lambda v:max(-128,min(127,v))
     frames.append(struct.pack('<BbBbbBBB',mapping[a[33]],clamp(round((x-oldx)*sign*25/32)),max(0,round((word(a,76)-word(a,12))*5/7)),clamp(round((word(b,9)-x)*sign*25/32)),clamp(round((word(b,76)-word(b,12))*5/7)),pose,flags,damage))
     oldx=x
     if not attached and release is None:release=b
    assert release is not None,(name,move,'unfinished grab')
    offset=len(blob);blob.extend(bytes(15));packed=b''.join(frames)
    frameoff=frame_blocks.get(packed)
    if frameoff is None:
     frameoff=len(blob);blob.extend(packed);frame_blocks[packed]=frameoff
    vx,vy=struct.unpack_from('<hh',release,50)
    struct.pack_into('<HHHhhHBBB',blob,offset,frameoff,0,0,vx*sign,vy,len(frames),0,0,0)
    report.append(dict(fighter=name,move=move,source=c['folder'],capture_tick=seq[0]['t'],start=start,updates=len(seq),damage=sum(f[-1] for f in frames),launch=[vx*sign,vy],profile=offset))
    return offset,start,rows
   chosen=candidates[0];profile,start,rows=encode(chosen);alternate=0
   if name=='zangief' and 33<=move<36:
    far=next((c for c in reversed(ranges) if c['profile']==move and any(r['b'][5]==6 for r in special_rows(c))),None)
    if far:alternate,_,_=encode(far)
   # Preserve the original helper's units; coordinate scaling belongs in runtime.
   if counter:
    seq=special_rows(whiff);window=[i+1 for i,r in enumerate(seq) if r['desc'][5]==4]
    assert window,(name,move,'missing counter window')
    dx=rx=dy=ry=0;flags=32;altstart=altrx=0
   elif name=='sodom' and 36<=move<39:
    seq=special_rows(whiff);window=[i for i,r in enumerate(seq) if r['desc'][3]]
    assert window,(name,move,'missing contact window')
    dx=rx=dy=ry=0;flags=4;altstart=altrx=0
   elif name=='akuma' and move>=90:
    window=[0];dx,rx,dy,ry=-5,24,-67 if move<93 else -38,19
    flags=2;altstart=altrx=0
   else:
    if name=='rolento' or name=='rose' and move>=45:
     details=R/f'build/reference-timing/{name}-grab-whiff'
     detailcases=load(details);checks=list(csv.reader((details/'grab-checks.csv').open()))
     # Log immediately before the original ground/center geometry, including
     # entries that bypass the general command-throw eligibility wrapper.
     checks=[r for r in checks if r[1]==('c1084b' if name=='rolento' else 'c106f2')]
    ci=next(i for i,c in enumerate(detailcases) if c['profile']==move);seq=special_rows(detailcases[ci])
    calls=[r for r in checks if (int(r[0])-2400)//720==ci]
    if not calls and name=='rose':
     contact=R/chosen['folder'];contact_cases=load(contact)
     ci=next(i for i,c in enumerate(contact_cases) if c['profile']==move)
     seq=special_rows(contact_cases[ci])
     if move>=45:
      contact=R/'build/reference-timing/rose-grab-entry';contact_cases=load(contact)
      ci=next(i for i,c in enumerate(contact_cases) if c['profile']==move);seq=special_rows(contact_cases[ci])
     calls=[r for r in csv.reader((contact/'grab-checks.csv').open()) if (int(r[0])-2400)//720==ci and (move<45 or r[1]=='c106f2')]
    assert calls,(name,move)
    groups={}
    for r in calls:
     index=next(i for i,v in enumerate(seq) if v['t']>=int(r[0]))
     key=tuple(int(x) for x in r[3:7]) if r[1] in ('c1fe2e','c106f2') else (int(r[3]),int(r[4]),0,0)
     groups.setdefault(key,[]).append(index)
    first=list(groups)[0];dx,rx,dy,ry=first;dx=dx-65536 if dx>=32768 else dx;dy=dy-65536 if dy>=32768 else dy
    if name=='rose':dx=(dx+128)%256-128
    window=groups[first];flags=int(name=='rose' or name=='zangief' and move>=45);altstart=altrx=0
    if alternate:
     second=list(groups)[1];altstart=min(groups[second]);altrx=second[1];window+=groups[second]
    if name=='rose' and move>=45:flags=18 if move==45 else 17
    if name=='rolento':
     window=sorted(i for values in groups.values() for i in values)
     positions={i:key[0] for key,values in groups.items() for i in values}
     alternate=len(blob);last=positions[min(window)]
     for age in range(min(window),max(window)+1):
      last=positions.get(age,last);blob.extend(struct.pack('<H',last))
     flags=8;dx=0
   blob[directory+identity*96+move]=len(entries)
   entries.append(struct.pack('<HHHHbBbBBBB',profile,alternate,min(window),max(window),dx,rx,dy,ry,flags,altstart,altrx))
   report[-1].update(window=[min(window),max(window)],box=[dx,rx,dy,ry],alternate_start=altstart,alternate_radius=altrx,eligibility='original helper calls; ground body edge / aerial actor center')
 (out/'command-grab-source.json').write_text(json.dumps(report,indent=2))
 records=len(blob);blob.extend(b''.join(entries));assert len(entries)<256
 return directory,records
