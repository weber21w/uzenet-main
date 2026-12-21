"""Bare-handed clip namespace, paired reactions and recovery resources."""
from collections import defaultdict
from itertools import groupby
from pathlib import Path
import json,struct,hashlib
from samsho4_combat import trace,action,word,long,clip,clean_cycle,FRAME_BYTES


def defense(directory):
 mapping=directory/'case-map.txt'
 if not mapping.exists():return trace(directory)
 rows=trace(directory,30)
 return {int(old):rows[int(new)] for new,old in (line.split() for line in mapping.read_text().splitlines())}


def reaction(rows,tick,side=2,end=None):
 """Keep one contact's reaction, stopping before another contact replaces it."""
 initial=action(next(r[side+1] for r in rows if r[0]==tick))
 previous=next((r for r in rows if r[0]==tick-1),None)
 start=tick-1 if previous and action(previous[side+1])==initial else tick
 selected=[]
 for r in rows:
  if r[0]<start:continue
  if end is not None and r[0]>=end:break
  if action(r[side+1]) in (0,1,2,3,4,5) and selected:break
  selected.append(r[side+1])
 assert selected
 return selected,start


def same_attack(normals,move):
 """A bare normal that whiffed in its contact capture borrows the contact of
 another normal playing the same original attack action."""
 hit=lambda m:any(r[1]<p[1] for p,r in zip(normals[17+m],normals[17+m][1:]))
 if hit(move):return move
 state=lambda m:next(action(r[2]) for r in normals[m+1] if r[0]>=27 and 0xb0<=action(r[2])<=0xbf)
 return next(m for m in range(16) if m!=move and state(m)==state(move) and hit(m))


def add_unarmed(exp,base,name,identity,captures):
 if not hasattr(exp,'unarmed_map'):
  exp.unarmed_map=[];exp.unarmed_report={};exp.unarmed_impacts=[];exp.unarmed_hurts=[];exp.unarmed_guards=[];exp.bare_profiles=[];exp.bare_reactions=[];exp.bare_recovery_timing=[];exp.bare_down_age=[]
 old={k:getattr(exp,k) for k in ('directory','movement','direct_directory','victory_directory','knockdown_directory','final_victory_directory')}
 stable=getattr(exp,'stable_body_palette',False);exp.stable_body_palette=True;exp.pose_ids.clear();exp.field_visuals.clear()
 ordinary=base/'unarmed'/name;normals=trace(ordinary/'normals');movement=trace(ordinary/'movement',8 if name=='haohmaru' else 6)
 defensive=defense(base/'bare-defense-fast'/name)
 recovery=trace(base/'bare-recovery-v2'/name,11)
 system=trace(base/'bare-systems'/name,26)
 aliases=list(range(256));proof=[];pose_cache={}
 # A reaction sprite missing from the bare captures (Ukyo's 0xcf) is the
 # same drawing in the armed dash captures.
 exp.resource_pose_directories=[captures/'dash-attacks'/name,captures/'dash-visuals'/name];exp.resource_pose_fallbacks=[]
 primary_count=len(exp.clips)-exp.clip_base;assert primary_count<=255,(name,'Primary namespace exceeds byte playback')
 exp.directory=ordinary/'normals';exp.movement=ordinary/'movement';exp.victory_directory=ordinary/'victory'
 exp.knockdown_directory=base/'bare-recovery-v2'/name;exp.final_victory_directory=ordinary/'victory'
 def add(primary,fields,folder,side=1,**kwargs):
  assert fields,(name,primary,'Missing bare actor stream')
  exp.direct_directory=folder
  # A pointer can occur in several original costume/weapon states. Scope
  # lookups to this source, rather than reusing an armed sprite snapshot.
  exp.directory=folder;exp.pose_ids=pose_cache.setdefault(str(folder),{})
  if side==2 and 'deltas' not in kwargs and kwargs.get('motion',True) and (folder/'motion.txt').exists():
   motion_rows={}
   for line in (folder/'motion.txt').read_text().splitlines():
    c,t,state,pc,_,_,_,d1,_=line.split()
    if pc!='4c7de':continue
    value=int(d1,16);value=value-(1<<32) if value&(1<<31) else value;key=(int(c),int(t)+1);motion_rows[key]=motion_rows.get(key,0)+value
   matched=None
   for case,rows in recovery.items():
    for n,r in enumerate(rows):
     if r[3] is fields[0]:matched=case,rows,n;break
    if matched:break
   if matched:
    case,rows,n=matched;fraction=word(rows[max(0,n-1)][3],0x30);deltas=[]
    for age in range(len(fields)):
     total=fraction+motion_rows.get((case,rows[n][0]+age),0);deltas.append(total>>16);fraction=total&65535
    kwargs['deltas']=deltas
  entry=exp.add(fields,side=side,max_dx=127,bare=True,**kwargs)
  if primary is not None:aliases[primary]=entry
  first,count=exp.clips[exp.clip_base+entry];raw=exp.frames[first*FRAME_BYTES:(first+count)*FRAME_BYTES]
  proof.append(dict(primary=primary,index=entry,source=str(folder),side=side,fields=len(fields),actions=sorted({action(a) for a in fields}),poses=[struct.unpack_from('<H',raw,n+1)[0] for n in range(0,len(raw),FRAME_BYTES)],durations=list(raw[::FRAME_BYTES])))
  return entry
 nfolder=ordinary/'normals';mfolder=ordinary/'movement';dfolder=base/'bare-defense-fast'/name;rfolder=base/'bare-recovery-v2'/name;sfolder=base/'bare-systems'/name
 add(0,clean_cycle(clip(normals[1],1,{1},66)),nfolder,motion=False)
 add(1,clean_cycle(clip(normals[49],1,{5,7},37)),nfolder,motion=False)
 add(2,clip(normals[45],1,{0x11,0x13,0x1d},26),nfolder)
 add(3,clip(normals[45],1,{0x1d},26),nfolder)
 for primary,case,states in ((4,1,{0x15,0x17,0x1d}),(5,2,{0x19,0x1b,0x1d}),(6,3,{0x36}),(7,3,{0x38} if name=='gaira' else {0x139}),(8,4,{0x3a}),(9,5,{0x17d}),(10,6,set(range(0x178,0x17c)))):
  fields=clip(movement[case],1,states,30)
  number=next(i for i,r in enumerate(movement[case]) if r[2] is fields[0]);origin=word(movement[case][max(0,number-1)][2],0x2e,True)
  add(primary,fields,mfolder,origin=origin)
 for primary,case in ((11,47),(12,48)):add(primary,clean_cycle([r[2] for r in normals[case] if 33<=r[0]<61]),nfolder)
 # As armed: Haohmaru's jumping C knocks down, the others use the air A.
 add(13,clip(defensive[46 if name=='haohmaru' else 29],2,{0xd9,0x1d},45),dfolder,side=2)
 add(14,clip(recovery[11],2,{0xff,0x18b,0x66,0x6a},40),rfolder,side=2)
 add(15,clip(defensive[66],2,{0x101},40),dfolder,side=2)
 victory=clip(trace(ordinary/'victory',1)[1],1,{0x8b,0x8d},40)
 runs=[list(g) for _,g in groupby(victory,key=lambda a:long(a,0x4e))];terminal=runs.pop()
 assert len(terminal)>=120 and action(terminal[0])==0x8d,(name,'Incomplete bare victory')
 add(16,[a for run in runs for a in run],ordinary/'victory');add(17,terminal[-60:],ordinary/'victory',motion=False)

 print('Bare core',name,flush=True)
 # Alias every resident normal's armed-defender clips to the real bare
 # defender counterpart. Keep three-phase lookups and their byte IDs intact.
 for move in range(16):
  rows=defensive[17+move];hits=[r for p,r in zip(rows,rows[1:]) if r[1]<p[1]]
  for phase,hit in enumerate(hits):
   primary=exp.impacts[(identity*16+move)*3+min(phase,2)][2]
   fields,_=reaction(rows,hit[0],end=hits[phase+1][0] if phase+1<len(hits) else None)
   add(primary,fields,dfolder,side=2)
  if move<12:
   rows=defensive[33+move];p=exp.impacts[(identity*16+move)*3]
   guarded=[b for t,h,a,b in rows if 30<=t and action(b) in (0x29,0x2b,0x2d,0x2f,0x31)]
   if p[3]!=255 and guarded:add(p[3],guarded,dfolder,side=2)

 impacts=[];hurts=[];guards=[]
 for move in range(16):
  fields=[r[2] for r in normals[move+1] if r[0]>=27 and 0xb0<=action(r[2])<=0xbf]
  add(18+move,fields,nfolder)
  rows=normals[17+move];hits=[r for p,r in zip(rows,rows[1:]) if r[1]<p[1]]
  if not hits:rows=normals[17+same_attack(normals,move)];hits=[r for p,r in zip(rows,rows[1:]) if r[1]<p[1]]
  # Multi-hit bare normals get their phases from attack() below.
  assert hits,(name,move,'Bare normal without contact')
  hp_tick=hits[0][0];before=next(r[2] for r in rows if r[0]==hp_tick-2)
  values=[exp.box_type_value((b[0],b[1],word(before,0x1e)))[4] for b in exp.box_records(before) if exp.box_type_value((b[0],b[1],word(before,0x1e)))[0]&0x80000000]
  raw=max(values);hit_fields=clip(rows,1,{action(fields[0])},27)
  pause=len(hit_fields)-len(fields);assert 0<=pause<=48,(name,move,'Bare hit pause')
  body,_=reaction(rows,hp_tick);hurts.append(add(None,body,nfolder,side=2))
  fall=any(action(a) in (0xd9,0xdb,0xe1,0xff,0x66,0x68) for a in body)
  guard_pause=0;guard=65535
  if move<12:
   rows=normals[33+move];guard_pause=max(0,len(clip(rows,1,{action(fields[0])},27))-len(fields))
   body=clip(rows,2,set(range(0x28,0x33)),30)
   if body:guard=add(None,body,nfolder,side=2)
  impacts.append([raw,pause,guard_pause,int(fall)]);guards.append(guard)
 exp.unarmed_impacts.append(impacts);exp.unarmed_hurts.append(hurts);exp.unarmed_guards.append(guards)

 # Original quick-rise, both rolls, prone waits and held-down healing.
 for side in range(2):
  offset=side*5;down=0x68 if side else 0x66;states=(0x70,0x72,0x74) if side else (0x6a,0x6c,0x6e)
  for choice,state in enumerate(states):
   rows=recovery[offset+choice+2];fields=clip(rows,2,{state,0x1d},33)
   events={n:16 for n,a in enumerate(fields) if action(a)==0x62 and (not n or action(fields[n-1])!=0x62)}
   primary=exp.recovery_lookup[identity][side][choice]
   begin=next(i for i,r in enumerate(rows) if r[3] is fields[0])
   add(primary,fields,rfolder,side=2,events=events,origin=word(rows[max(0,begin-1)][3],0x2e,True))
  rows=recovery[offset+1];fields=clip(rows,2,{down,states[0]},33)
  add(exp.down_lookup[identity][side],fields,rfolder,side=2)
  rows=recovery[offset+5];fields=clip(rows,2,{0x2ea if side else 0x2e8},33)
  add(exp.heal_lookup[identity][side],fields,rfolder,side=2,events={n:128 for n in range(len(fields))})
 # The captured turn (62) is common to normal and healed rises.
 fields=[]
 for rows in recovery.values():
  candidate=[b for t,h,a,b in rows if t>=33 and action(b)==0x62]
  if len(candidate)>len(fields):fields=candidate
 if fields:add(exp.turn_lookup[identity],fields,rfolder,side=2,events={0:16})

 print('Bare normals/recovery',name,flush=True)
 finish_unarmed(exp,base,name,identity,captures,aliases,add,system,recovery)

 # Resource coverage is explicit. The later system/pursuit extension adds its
 # own aliases before this table is emitted; no secondary ID enters p.clip.
 exp.unarmed_map.append(aliases)
 exp.unarmed_report[name]=dict(aliases=proof,primary_count=primary_count,normal_impacts=impacts,normal_hurts=hurts,normal_guards=guards,
  resources=exp._bare_current,
  source_sha256={str(p):hashlib.sha256((p/'combat.bin').read_bytes()).hexdigest() for p in (nfolder,dfolder,rfolder,sfolder)})
 for key,value in old.items():setattr(exp,key,value)
 exp.stable_body_palette=stable;exp.resource_pose_directories=[]

# A common request identifies a defender animation independently of the
# attacker. Secondary directory IDs let fists retain that pairing across
# all roster matchups without widening the checksummed playback structure.
BARE_HURTS=[*range(0xc6,0xe4),*range(0xfe,0x102),*range(0x12e,0x136),*range(0x17e,0x18e),*range(0x22c,0x230),*range(0x2a2,0x2aa),0x50e,0x50f]
PAUSE={0x43b02,0x43b1c}

def damage_rows(folder):
 values={}
 for line in (folder/'damage.txt').read_text().splitlines():
  c,pc,v,_,target=line.split()
  if pc=='44f0e' and target=='108612':values.setdefault(int(c),[]).append(int(v,16))
 return values

def finish_unarmed(exp,base,name,identity,captures,aliases,add,system,recovery):
 ordinary=base/'unarmed'/name;nfolder=ordinary/'normals';sfolder=base/'bare-systems'/name
 mixed_folder=base/'bare-mixed-normals'/name;both_folder=base/'bare-system-defenders'/name;dash_folder=base/'bare-dash-v2'/name
 for folder in (mixed_folder,both_folder,dash_folder):assert (folder/'complete').exists(),(folder,'Pending bare capture')
 mixed=defense(mixed_folder);both=trace(both_folder,12);dash=trace(dash_folder,13)
 bare_combos=base/'bare-combos'/name;combos=trace(bare_combos,15)
 normal=trace(nfolder)
 datasets=[(nfolder,normal),(base/'bare-defense-fast'/name,defense(base/'bare-defense-fast'/name)),(mixed_folder,mixed),(sfolder,system),(both_folder,both),(dash_folder,dash),(bare_combos,combos),(base/'bare-recovery-v2'/name,recovery)]
 # Use terminal contacts, which include the complete recovery rather than
 # another hit interrupting the animation. Retain exact resource provenance.
 catalog={};candidates={}
 for folder,cases in datasets:
  for case,rows in cases.items():
   hits=[r[0] for a,r in zip(rows,rows[1:]) if a[1]>r[1]]
   for phase,tick in enumerate(hits):
    initial=action(next(r[3] for r in rows if r[0]==tick-1))
    if initial not in BARE_HURTS:continue
    fields,start=reaction(rows,tick,end=hits[phase+1] if phase+1<len(hits) else None)
    end=next((r for r in rows if r[0]==start+len(fields)),None)
    complete=end is not None and action(end[3]) in range(6)
    key=(complete,len(fields))
    candidates.setdefault(initial,[]).append((key,fields,folder,start,case))
 for kind,options in candidates.items():
  # All fall variants retain their original prone/rise frames. The source
  # normal's light standalone hit is the fallback for an uncaptured kind.
  # Take the best capture whose folder holds every sprite it shows.
  for quality,fields,folder,start,case in sorted(options,key=lambda o:o[0],reverse=True):
   try:catalog[kind]=add(None,fields,folder,side=2);break
   except ValueError as error:
    if 'Missing arcade sprite' not in str(error):raise
  if kind not in catalog:
   # Hanzo's bare 0xc9 was captured only without its sprites. The engine then
   # plays the fighter's ordinary bare reaction for that request.
   exp.bare_missing_reactions=getattr(exp,'bare_missing_reactions',[])+[(name,hex(kind))]
   print('Bare reaction without sprites',name,hex(kind),flush=True)
 reaction_table=[catalog.get(kind,65535) for kind in BARE_HURTS];exp.bare_reactions.append(reaction_table)
 def bare_alias(primary,armed_kind):
  if primary==255:return
  target=armed_kind+1
  if target in catalog:aliases[primary]=catalog[target]
 # Normal and combination hurt byte IDs retain their existing public ABI.
 from samsho4_combos import HURTS
 for primary,kind in zip(exp.combo_hurt[identity],HURTS):bare_alias(primary,kind)
 # Standalone system reactions and rising attacks use their real initial
 # source request to select the corresponding bare common animation.
 armed_system=trace(captures/'system-actions'/name,12)
 for info in exp.system_report[name].values():
  rows=armed_system[info['near_case']];hits=[r for a,r in zip(rows,rows[1:]) if a[1]>r[1]]
  for primary,hit in zip(info['reactions'],hits):bare_alias(primary,action(hit[3]))
 for attacker,phases in zip(('haohmaru','genjuro'),exp.rising_reactions[identity]):
  cases=trace(captures/'rising-reactions'/attacker/name,3)
  for case,primaries in enumerate(phases,1):
   hits=[r for a,r in zip(cases[case],cases[case][1:]) if a[1]>r[1]]
   for primary,hit in zip(primaries,hits):bare_alias(primary,action(hit[3]))
 # Direct specials' mirror reaction IDs are per-fighter, just like their
 # normal reactions. Their published reports record the source request.
 from samsho4_special_commands import DIRECT,direct_cases
 if name in DIRECT:
  src=trace(captures/'specials'/name,len(direct_cases(name)))
  for entry in exp.direct_report[name].values():
   if not isinstance(entry,dict) or 'near_case' not in entry:continue
   hits=[r for a,r in zip(src[entry['near_case']],src[entry['near_case']][1:]) if a[1]>r[1]]
   reactions=entry.get('reactions',[])
   for primary,hit in zip(reactions,hits):
    if isinstance(primary,int):bare_alias(primary,action(hit[3]))
 print('Bare reaction catalog',name,len(catalog),flush=True)
 profiles=[];attack_proof=[]
 def attack(primary,folder,rows,hit_rows,case,hit_case,states,hit_folder=None):
  hit_folder=hit_folder or folder
  fields=clip(rows,1,states,27);assert fields,(name,case,'Bare attack absent')
  # Strip only actual ROM hitstop handlers; the input/setup frame remains.
  fields=[a for a in fields if long(a,0) not in PAUSE]
  hits=[r for a,r in zip(hit_rows,hit_rows[1:]) if a[1]>r[1]]
  raws=damage_rows(hit_folder).get(hit_case,[])
  assert 1<=len(hits)<=3 and len(raws)==len(hits),(name,case,hit_case,'Bare contacts',len(hits),raws)
  # The engine picks a profile by phase&1, so a third contact reuses the first.
  if len(hits)==3:assert raws[2]==raws[0],(name,case,'Third bare contact differs',raws)
  phases={};stats=[]
  contact_pointers=[long(next(r[2] for r in hit_rows if r[0]==h[0]-2),0x4e) for h in hits]
  phase=0
  for actor in fields:
   ptr=long(actor,0x4e)
   if ptr in contact_pointers:phase=contact_pointers.index(ptr)
   phases[ptr]=phase
  for n,(hit,raw,ptr) in enumerate(zip(hits,raws,contact_pointers)):
   target=action(next(r[3] for r in hit_rows if r[0]==hit[0]-1))
   if hit_folder==nfolder or (hit_folder==dash_folder and hit_case>=10):target-=1
   assert target in BARE_HURTS,(name,target)
   pause=sum(long(r[2],0x4e)==ptr and action(r[2]) in states for r in hit_rows)-sum(long(a,0x4e)==ptr for a in fields)
   pause=max(0,min(48,pause))
   body,_=reaction(hit_rows,hit[0],end=hits[n+1][0] if n+1<len(hits) else None)
   fall=any(action(a) in (0xd8,0xd9,0xda,0xdb,0xe0,0xe1,0xe2,0xe3,0xfe,0xff,0x65,0x66,0x67,0x68) for a in body)
   stats.append([raw,pause,0,int(fall),BARE_HURTS.index(target)])
  entry=add(primary,fields,folder,phases=phases,origin=word(rows[max(0,next(i for i,r in enumerate(rows) if r[2] is fields[0])-1)][2],0x2e,True))
  stats=stats[:2];profiles.append(stats+[[0]*5]*(2-len(stats)));attack_proof.append(dict(primary=primary,case=case,hit_case=hit_case,directory=str(folder),hit_directory=str(hit_folder),index=entry,stats=stats,contacts=[h[0] for h in hits]))
 for move in range(16):
  # The already-exported normal is replaced with explicit contact phase data.
  hit_case=17+same_attack(normal,move)
  attack(18+move,nfolder,normal[move+1],normal[hit_case],move+1,hit_case,set(range(0xb0,0xc0)))
  if move<12:
   rows=normal[33+move];state=action(clip(normal[move+1],1,set(range(0xb0,0xc0)),27)[0])
   profiles[-1][0][2]=max(0,len(clip(rows,1,{state},27))-len(clip(normal[move+1],1,{state},27)))
 for kind,(far,near,state) in enumerate(((1,2,0xc2),(5,6,0xb3),(7,8,0xb4),(9,10,0xb5))):
  primary=exp.system_report[name][('overhead','forward_kick','back_low_kick','forward_low_kick')[kind]]['clip']
  attack(primary,sfolder,system[far],system[near],far,near,{state})
 for move in range(4):
  hit_case=move+6;hit_source=dash;hit_folder=dash_folder
  if not any(p[1]>r[1] for p,r in zip(dash[hit_case],dash[hit_case][1:])):hit_case+=4
  if not any(p[1]>r[1] for p,r in zip(dash[hit_case],dash[hit_case][1:])):hit_case=move+13;hit_source=system;hit_folder=sfolder
  attack(exp.dash_attacks[identity][move],dash_folder,dash[move+2],hit_source[hit_case],move+2,hit_case,{0x250,0x251},hit_folder)
 exp.bare_profiles.append(profiles)

 print('Bare attack profiles',name,flush=True)
 # Bare guard-break participants have distinct clips even when the opposing
 # fighter still has a weapon. Reuse the same paired placement machinery.
 gfolder=base/'bare-guards'/name;guards=trace(gfolder,3)
 for kind,(folder,rows,case,side,states) in enumerate(((gfolder,guards[3],3,1,{0x52}),(sfolder,system[25],25,1,{0x54}),(gfolder,guards[1],1,1,{0x58}),(sfolder,system[25],25,2,{0xe5,0xe7}),(gfolder,guards[2],2,2,{0xe9,0xeb,0x62}))):
  # Push owner must be bare, unlike case25's armed owner.
  if kind==1:folder=both_folder;rows=both[11];case=11
  # Hanzo's bare guard capture shows another move; the bare-on-bare capture
  # has the same broken-guard victim.
  if kind==4 and not any(action(r[3])==0xe9 for r in rows):folder=both_folder;rows=both[12];case=12
  fields=clip(rows,side,states,33);assert fields,(name,kind,'Bare guard participant')
  events={};deltas=[];steps={};begin=next(i for i,r in enumerate(rows) if r[side+1] is fields[0]);start=rows[begin][0]
  if side==2 and (folder/'motion.txt').exists():
   for line in (folder/'motion.txt').read_text().splitlines():
    c,t,state,pc,_,_,_,d1,_=line.split()
    if int(c)==case and pc=='4c7de':
     value=int(d1,16);value=value-(1<<32) if value&(1<<31) else value;steps[int(t)+1]=steps.get(int(t)+1,0)+value
  fraction=word(rows[max(0,begin-1)][side+1],0x30)
  for n,actor in enumerate(fields):
   state=action(actor)
   if side==1:dx=0
   elif state in (0xe5,0xe9):events[n]=64;dx=word(actor,0x2e,True)-word(rows[begin+n][2],0x2e,True);fraction=word(actor,0x30)
   else:
    total=fraction+steps.get(start+n,0);dx=total>>16;fraction=total&65535
    if state in (0xe7,0x62) and (not n or action(fields[n-1])!=state):events[n]=16
   deltas.append(dx)
  add(exp.guard_lookup[identity][kind],fields,folder,side=side,events=events,deltas=deltas)
 # Both bare and armed attackers use the same pursuit timing and ballistic
 # path. Only their original body clips and the bare prone hurt differ.
 add(exp.down_attack_lookup[identity][0],clip(system[17],1,{0x28a},33),sfolder)
 rows=system[19]
 boundaries=[next(t for t,h,a,b in rows if action(a)==0x2e6),*[next(t for t,h,a,b in rows if long(a,0)==pc) for pc in (0x46230,0x46258,0x46286,0x462ac)]]
 boundaries.append(next(t for t,h,a,b in rows if t>boundaries[-1] and action(a)!=0x2e6))
 for primary,lo,hi in zip(exp.leap_lookup[identity],boundaries,boundaries[1:]):
  fields=[]
  for t,h,a,b in rows:
   if lo<=t<hi:
    actor=bytearray(a);actor[0x32:0x36]=bytes(4);fields.append(bytes(actor))
  add(primary,fields,sfolder,motion=False)
 ages=[]
 for side,case in enumerate((22,23)):
  rows=system[case];hit=next(r for a,r in zip(rows,rows[1:]) if a[1]>r[1]);initial=0x28e if side else 0x28c;tick=hit[0]
  begin=tick-1 if action(next(r[3] for r in rows if r[0]==tick-1))==initial else tick
  down=next(t for t,h,a,b in rows if action(b)==(0x68 if side else 0x66))
  early=next(t for t,h,a,b in rows if t>=begin and long(b,0)==0x4dc44)-1
  late=next(t for t,h,a,b in rows if t>early and long(b,0)==0x4f868)
  source=clip(rows,2,{initial,0x6a,0x70},begin)
  events={t-begin:64|(16 if side else 0)|(8 if t>=late else 0) for t in range(early,next(t for t,h,a,b in rows if t>late and action(b) in (0x6a,0x70)))}
  add(exp.down_hurt[identity][side],source,sfolder,side=2,events=events,deltas=[0]*len(source));ages.append(begin-down)
 exp.bare_down_age.append(ages)
 early=[]
 for side in range(2):
  rows=recovery[side*5+3];down=next(t for t,h,a,b in rows if action(b)==(0x68 if side else 0x66));roll=next(t for t,h,a,b in rows if action(b)==(0x72 if side else 0x6c));early.append(roll-down-1)
 exp.bare_recovery_timing.append(early)
 # Keep the authoritative request catalog alongside the per-clip source proof.
 exp._bare_current=dict(catalog={hex(k):v for k,v in catalog.items()},attacks=attack_proof)
 add_bare_final(exp,base,name,identity,aliases,add)

def add_bare_final(exp,base,name,identity,aliases,add):
 folder=base/'bare-finals'/name;assert (folder/'complete').exists(),(name,'Bare final capture pending')
 rows=trace(folder,1)[1]
 death=next(r[0] for p,r in zip(rows,rows[1:]) if r[0]>700 and p[1]>0 and r[1]==0)
 win=next(t for t,h,a,b in rows if t>death and action(a) in (0x8b,0x2ec,0x91,0x93))
 fields=[a for t,h,a,b in rows if t>=win and action(a) in (0x8b,0x8d,0x2ec,0x91,0x93)]
 runs=[list(g) for _,g in groupby(fields,key=lambda a:long(a,0x4e))];terminal=runs.pop()
 assert len(terminal)>=120,(name,'Bare final victory incomplete')
 add(exp.final_victories[identity],[a for run in runs for a in run],folder)
 add(exp.final_holds[identity],terminal[-60:],folder,motion=False)
 old=exp.directory,exp.direct_directory
 exp.directory=exp.direct_directory=folder;exp.pose_ids.clear()
 from samsho4_visuals import finishing_clip
 # Stop where the winner leaves the snapshots (Kyoshiro's bare exit).
 import numpy as np
 from samsho4_visuals import scene
 end=win+120
 for t,h,a,b in rows:
  if win<=t<end:
   try:scene(exp.neo,np.fromfile(folder/f'finish-{t+(t&1):04d}.bin',dtype='<u2'),a)
   except ValueError:end=t;break
 index,proof=finishing_clip(exp,folder,folder,name,end=end)
 aliases[exp.final_clips[identity]]=index
 exp.directory,exp.direct_directory=old
 if not hasattr(exp,'bare_final_after'):exp.bare_final_after=[]
 exp.bare_final_after.append(win-death)
 exp._bare_current['final']=dict(index=index,**proof)


def thin_bare(exp,identity,name,hold,count):
 """Hold bare-handed drawings longer (every hold-th one) so that the largest
 matchups fit in SPI RAM. Drawings that armed clips also show are kept."""
 from samsho4_combos import thin
 base=exp.profiles[identity][0]
 # count: the fighter's clips before later extensions (special moves) were added.
 first=exp.unarmed_report[name]['primary_count']
 return thin(exp,identity,hold,own=set(range(base+first,base+count)))
