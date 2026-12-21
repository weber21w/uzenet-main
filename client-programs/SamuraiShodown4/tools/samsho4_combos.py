"""Executed Slash combination branches and their original paired reactions."""
import json,struct,hashlib
from pathlib import Path
from samsho4_combat import trace,action,long,word,FRAME_BYTES
ACTIONS=[0x2a0,0x2a1,0x2b0,0x2b1,0x2b2,0x2b4,0x2b5,0x2b6,*range(0x2c0,0x2cd),0x2b3,0x2b7,0x2b8,0x2b9]
# These are actual reaction requests in the 13 fighters' contact captures.
HURTS=[0x2a2,0x2a6,0x2a8,0xfe,0x12e,0x22e,0x130,0xda,0x22c,0x50e,0xc6,0xe0]
PAUSE={0x43b02,0x43b1c}
def contacts(rows,kind,start,end):
 result=[]
 for prev,hit in zip(rows,rows[1:]):
  if prev[1]<=hit[1] or not start+2<=hit[0]<end+2:continue
  before=next((r for r in rows if r[0]==hit[0]-2),hit)
  if action(before[2])!=kind:continue
  victim=next((r[3] for r in rows if r[0]==hit[0]-1),hit[3])
  result.append((before,victim,hit[0],prev[1]-hit[1]))
 return result

def add_combos(exp,base,name):
 if not hasattr(exp,'combo_lookup'):
  exp.combo_lookup=[];exp.combo_profiles=[];exp.combo_hurt=[];exp.combo_report={};exp.combo_tokens=[];exp.combo_graphs=[];exp.combo_rates=[];exp.combo_b_profiles=[]
 for row in exp.combo_hurt:row.extend([255]*(len(HURTS)-len(row)))
 old=exp.direct_directory;stable=getattr(exp,'stable_body_palette',False);exp.stable_body_palette=True
 directory=base/'combo-prefixes-v3'/name
 if directory.exists():assert (directory/'routes.json').exists(),(name,'Capture pending')
 else:directory=base/'combo-prefixes-v2'/name
 cases=trace(directory,31);starter=trace(base/'combo-starters'/name,1)[1]
 locations={};segments={}
 for case,rows in cases.items():
  begin=0
  while begin<len(rows):
   kind=action(rows[begin][2]);end=begin+1
   while end<len(rows) and action(rows[end][2])==kind:
    if kind==0x2b4 and word(rows[end][2],0x4c)==0 and word(rows[end-1][2],0x4c)>0:break
    end+=1
   if kind in ACTIONS:segments.setdefault(kind,[]).append((case,rows,rows[begin:end]))
   begin=end
 assert 0x2a0 in segments,(name,'Missing CD starter')
 node_clips=[];profiles=[];proof=[]
 for index,kind in enumerate(ACTIONS):
  if kind not in segments and kind!=0x2a1:
   node_clips.append(255);profiles.append([[255,[0]*6,[0]*6,[0]*6,0,128,0],255]);proof.append(dict(action=kind,available=False));continue
  exp.direct_directory=directory
  if kind==0x2a0:
   case,all_rows,segment=next(v for v in segments[kind] if v[0]==23)
  elif kind==0x2a1:
   all_rows=starter;segment=[r for r in starter if action(r[2])==kind];case=1;exp.direct_directory=base/'combo-starters'/name
  else:
   options=[v for v in segments[kind] if action(v[1][-1][2])!=kind]
   if kind==0x2b4 and any(v[0]==6 for v in options):options=[v for v in options if v[0]==6]
   case,all_rows,segment=max(options,key=lambda v:len(v[2]))
  assert segment,(name,hex(kind),'Missing complete action')
  start,end=segment[0][0],segment[-1][0]+1
  fields=[r[2] for r in segment]
  events={n:128 for n,a in enumerate(fields) if not word(a,0x7c)&0x100}
  hits=contacts(starter,kind,0,1000) if index==0 else [] if index==1 else contacts(all_rows,kind,start,end)
  raw=[];hurt=[];fall=0;phases={}
  for phase,(before,victim,tick,damage) in enumerate(hits):
   target=action(victim);assert target in HURTS,(name,hex(kind),hex(target))
   hurt.append(HURTS.index(target));fall|=(target in (0xfe,0x12e,0x130,0xda,0x50e,0xe0))<<phase
   boxes=exp.box_records(before[2]);values=[exp.box_type_value((b[0],b[1],word(before[2],0x1e)))[4] for b in boxes if exp.box_type_value((b[0],b[1],word(before[2],0x1e)))[0]&0x80000000]
   raw.append(max(values or [0]));pointer=long(before[2],0x4e)
   assert pointer not in phases or phases[pointer]==phase,(name,hex(kind),'Repeated contact pointer needs field phases')
   phases[pointer]=phase
  assert len(hurt)<=6
  origin=next((word(a,0x2e,True) for t,h,a,b in all_rows if t==start-1),word(fields[0],0x2e,True))
  entry=exp.add(fields,events=events,phases=phases,origin=origin,max_dx=127);node_clips.append(entry)
  ages=[before[0]-start for before,_,_,_ in hits]
  assert all(0<=v<256 for v in ages),(name,kind,'Contact age')
  profiles.append([[entry,(raw+[0]*6)[:6],(ages+[0]*6)[:6],(hurt+[0]*6)[:6],fall,128,0],0])
  first,count=exp.clips[exp.clip_base+entry];records=exp.frames[first*FRAME_BYTES:(first+count)*FRAME_BYTES]
  proof.append(dict(action=kind,case=case,start=start,end=end,clip=entry,fields=len(fields),raw=raw,hurt=hurt,fall=fall,poses=[struct.unpack_from('<H',records,n+1)[0] for n in range(0,len(records),FRAME_BYTES)],durations=list(records[::FRAME_BYTES]),contacts=[dict(tick=tick,damage=damage,request=action(victim)) for _,victim,tick,damage in hits]))
 alternates=[];alternate_profiles=[];alternate_proof=[]
 for source_case in (4,7):
  options=[v for v in segments[0x2b4] if v[0]==source_case]
  case,all_rows,segment=options[-1]
  exp.direct_directory=directory;fields=[r[2] for r in segment];start,end=segment[0][0],segment[-1][0]+1
  events={n:128 for n,a in enumerate(fields) if not word(a,0x7c)&0x100}
  hits=contacts(all_rows,0x2b4,start,end);raw=[];hurt=[];ages=[];fall=0;phases={}
  for phase,(before,victim,tick,damage) in enumerate(hits):
   kind=action(victim);assert kind in HURTS,(name,kind)
   hurt.append(HURTS.index(kind));ages.append(before[0]-start)
   fall|=(kind in (0xfe,0x12e,0x130,0xda,0x50e,0xe0))<<phase
   values=[exp.box_type_value((b[0],b[1],word(before[2],0x1e)))[4] for b in exp.box_records(before[2]) if exp.box_type_value((b[0],b[1],word(before[2],0x1e)))[0]&0x80000000]
   raw.append(max(values or [0]));phases[long(before[2],0x4e)]=phase
  entry=exp.add(fields,events=events,phases=phases,origin=word(next(r[2] for r in all_rows if r[0]==start-1),0x2e,True),max_dx=127)
  alternates.append(entry);alternate_profiles.append([entry,(raw+[0]*6)[:6],(ages+[0]*6)[:6],(hurt+[0]*6)[:6],fall,128,0])
  alternate_proof.append(dict(action=0x2b4,case=case,start=start,end=end,clip=entry,contacts=[dict(tick=t,damage=d,request=action(v)) for _,v,t,d in hits],raw=raw,hurt=hurt,fall=fall))
 exp.combo_b_profiles.append(alternate_profiles)
 for kind in HURTS:
  best=[];target_source=None
  for case,rows in {**cases,32:starter}.items():
   for n,row in enumerate(rows):
    if action(row[3])!=kind or n and action(rows[n-1][3])==kind:continue
    selected=[]
    for v in rows[n:]:
     if action(v[3]) not in (kind,0x18a,0x65,0x67,0x69,0x6f):break
     selected.append(v[3])
    if len(selected)>len(best):best=selected;target_source=base/'combo-starters'/name if case==32 else directory
  if not best:locations[kind]=255;continue
  exp.direct_directory=target_source
  locations[kind]=exp.add(best,side=2,max_dx=127)
 exp.combo_lookup.append(node_clips+alternates);exp.combo_profiles.append(profiles);exp.combo_hurt.append([locations[k] for k in HURTS])
 token_data=exp.p1[0x40650:0x40750];tokens=[]
 for n in range(32):
  mask,button,act,request,extra=struct.unpack_from('>BBHBB',token_data,n*8)
  tokens.append([mask,button,ACTIONS.index(act) if act in ACTIONS else 255,request,extra])
 exp.combo_tokens.append(tokens)
 from build_samsho4 import ROSTER
 fid=dict(ROSTER)[name];root=long(exp.p1,0x3fc50+fid*16);graph=long(exp.p1,root+21*8)
 graph_rows=[]
 for n in range(12):
  row=list(exp.p1[graph+n*16:graph+n*16+16]);graph_rows.append(row)
  if row[0]==255:break
 exp.combo_graphs.append(graph_rows+[[255]*16 for _ in range(12-len(graph_rows))])
 exp.combo_rates.append([word(exp.p1,0x5cb52+n*2) for n in range(16)])
 exp.combo_report[name]=dict(available=True,nodes=proof,alternate_b=alternates,alternate_nodes=alternate_proof,directory=str(directory),hurt_clips=locations,trace_sha256=hashlib.sha256((directory/'combat.bin').read_bytes()).hexdigest())
 exp.direct_directory=old;exp.stable_body_palette=stable

def annotate_normal_cancels(exp,captures,identity,name):
 """Add the actor's real 7c.8 cancel lock without changing any body/collision data."""
 from samsho4_combat import MOVES,ZANKURO_MOVES
 from build_samsho4 import ROSTER
 if not hasattr(exp,'normal_cancel_report'):exp.normal_cancel_report={}
 if name in exp.normal_cancel_report and exp.normal_cancel_report[name][0].get('lock_mask')==0x2000:return
 cases=trace(captures/name);fid=ROSTER[identity][1];details=[]
 for move,request in enumerate(ZANKURO_MOVES if fid==13 else MOVES):
  fields=[a for t,h,a,b in cases[move+1] if t>=27 and action(a)==request]
  index=exp.profiles[identity][0]+18+move;first,count=exp.clips[index]
  records=exp.frames[first*FRAME_BYTES:(first+count)*FRAME_BYTES]
  expanded=[bytes(records[n:n+FRAME_BYTES]) for n in range(0,len(records),FRAME_BYTES) for _ in range(records[n])]
  assert len(fields)==len(expanded),(name,move,'Normal source length changed')
  chunks=[];cancel=[]
  for age,(actor,record) in enumerate(zip(fields,expanded)):
   r=bytearray(record);r[0]=1;r[5]&=127
   if word(actor,0x7c)&0x2000:r[5]|=128;cancel.append(age)
   if chunks and chunks[-1][1:]==r[1:] and chunks[-1][0]<255:chunks[-1][0]+=1
   else:chunks.append(r)
  begin=len(exp.frames)//FRAME_BYTES;exp.frames.extend(b''.join(chunks));exp.clips[index]=(begin,len(chunks))
  details.append(dict(move=move,request=request,fields=len(fields),cancel_fields=cancel,lock_mask=0x2000))
 exp.normal_cancel_report[name]=details

def configure_rates(exp,base):
 """The executed MVS controller class selects the combo damage table."""
 from build_samsho4 import ROSTER
 for index,(name,_) in enumerate(ROSTER):
  data=(base/'combo-prefixes-v2'/name/'system-control.bin').read_bytes()
  classes={data[n+4+0x57]&3 for n in range(0,len(data),1028) if struct.unpack_from('<HH',data,n)==(1,43)}
  assert len(classes)==1,(name,'Missing controller class')
  cls=classes.pop();address=long(exp.p1,0x452dc+cls*4)
  exp.combo_rates[index]=[word(exp.p1,address+n*2) for n in range(16)]
  exp.combo_report[name]['damage_table']=address;exp.combo_report[name]['controller_class']=cls

def configure_contacts(exp):
 """Use the collision actually selected by the ROM, including scale resets."""
 for identity,(name,report) in enumerate(exp.combo_report.items()):
  cache={}
  for node,profile in [(n,exp.combo_profiles[identity][i][0]) for i,n in enumerate(report['nodes']) if n.get('available',True)]+list(zip(report['alternate_nodes'],exp.combo_b_profiles[identity])):
   if not node.get('contacts'):continue
   folder=Path(report['directory']) if node['action']!=0x2a0 else Path(report['directory']).parents[1]/'combo-starters'/name
   if folder not in cache:
    controls=(folder/'system-control.bin').read_bytes()
    ctrl={struct.unpack_from('<HH',controls,n):controls[n+4:n+516] for n in range(0,len(controls),1028)}
    rows=trace(folder,1 if node['action']==0x2a0 else 31);values={}
    for line in (folder/'damage.txt').read_text().splitlines():
     c,pc,raw,_,target=line.split()
     if pc=='44f0e' and target=='108612':values.setdefault(int(c),[]).append(int(raw,16))
    result={}
    for c,stream in rows.items():
     hits=[r[0] for a,r in zip(stream,stream[1:]) if a[1]>r[1]]
     assert len(hits)==len(values.get(c,[])),(name,c,'Damage pipeline alignment')
     result.update({(c,t):(v,ctrl[c,t-1][0x6e]) for t,v in zip(hits,values.get(c,[]))})
    cache[folder]=result
   scale=0
   for phase,hit in enumerate(node['contacts']):
    raw,column=cache[folder][1 if node['action']==0x2a0 else node['case'],hit['tick']]
    profile[1][phase]=raw;scale|=bool(column)<<phase
    hit['raw']=raw;hit['scaled']=bool(column)
   profile[5]=1 if node['action']==0x2a0 else scale

NODE_PHASES=5
def write_nodes(exp,identity,bank):
 """Append one fighter's combination nodes and paired reactions to its combat bank."""
 if not identity:exp.combo_offsets=[]
 exp.combo_offsets.append(len(bank));lookup=exp.combo_lookup[identity]
 profiles=[p for p,_ in exp.combo_profiles[identity]]+exp.combo_b_profiles[identity]
 assert len(profiles)==len(lookup)==27
 for clip,(entry,raw,ages,hurt,fall,scaled,_) in zip(lookup,profiles):
  assert entry==clip and not any(raw[NODE_PHASES:])
  bank.extend((clip,fall,scaled))
  for hit in zip(raw[:NODE_PHASES],ages,hurt):bank.extend(hit)
 bank.extend(exp.combo_hurt[identity])

def write_tables(exp,lines):
 """The graph tokens and damage rates are common; three graphs serve everyone."""
 rows=lambda v:json.dumps(v).replace('[','{').replace(']','}')
 assert all(v==exp.combo_tokens[0] for v in exp.combo_tokens) and all(v==exp.combo_rates[0] for v in exp.combo_rates)
 graphs=[]
 for graph in exp.combo_graphs:
  if graph not in graphs:graphs.append(graph)
 lines.append('#define SS4_COMBO_NODE_COUNT 25');lines.append(f'#define SS4_COMBO_NODE_BYTES {3+3*NODE_PHASES}')
 for key,ctype,dim,data in (('paths','uint32_t','[]',exp.combo_offsets),('graph','uint8_t','[]',[graphs.index(g) for g in exp.combo_graphs]),
   ('graphs','uint8_t','[][12][16]',graphs),('tokens','uint8_t','[][3]',[v[:3] for v in exp.combo_tokens[0]]),('rates','uint8_t','[]',exp.combo_rates[0])):
  lines.append(f'static const {ctype} ss4_combo_{key}{dim} FLASH={rows(data)};')

def thin(exp,identity,hold,own=None):
 """Show every hold-th drawing that only the combinations (or the given clips)
 use; timing and boxes stay. Returns the bytes of both facings they still add."""
 from samsho4_combat import FRAME_BYTES
 base=exp.profiles[identity][0];end=exp.profiles[identity+1][0] if identity+1<len(exp.profiles) else len(exp.clips)
 if own is None:own={base+c for c in exp.combo_lookup[identity]+exp.combo_hurt[identity] if c!=255}
 # Execution clips are loaded only against particular opponents.
 rare={base+c for c in [*exp.execution_clips[identity],*(v for pair in exp.execution_reactions[identity] for v in pair)] if c!=255}
 pose=lambda n:struct.unpack_from('<H',exp.frames,n*FRAME_BYTES+1)[0]
 fields=lambda c:range(exp.clips[c][0],sum(exp.clips[c]))
 # Drawings that other clips show at another offset already share their pixels.
 image=lambda p:(exp.art[p][0],*(c.tobytes() for c in exp.art[p][3]))
 shared={image(p) for p in {pose(n) for c in range(base,end) if c not in own and c not in rare for n in fields(c)}};added={}
 for clip in sorted(own):
  kept=last=None;count=0
  for n in fields(clip):
   value=pose(n);key=image(value)
   if key in shared or key in added:kept=value;last=value;count=0;continue
   if value!=last:count=0 if kept is None else count+1
   last=value
   if kept is None or not count%hold:
    kept=value;added[key]=exp.art[value][0][0]*exp.art[value][0][1]
   struct.pack_into('<H',exp.frames,n*FRAME_BYTES+1,kept)
 return sum(added.values())
