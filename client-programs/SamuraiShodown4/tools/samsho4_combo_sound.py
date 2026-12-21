"""Bank combination casts and contacts without consuming byte-wide SFX IDs."""
import hashlib,json,struct
from pathlib import Path
from samsho4_sound import samples,IMPACTS,ATTACK_VOICES

# Preserve the existing system/guard/pursuit request encodings.
RESERVED={*(k*8+p for k in range(4) for p in range(7)),32,40,41,48,49,56,57,64,65,66,67,72,73}

class Cues:
 def __init__(self,encode):
  self.encode=encode;self.payload=bytearray();self.locations={};self.fighters={};self.fighter_codes={};self.current=None;self.entries=None;self.codes=None
 def fighter(self,name):
  self.current=name;self.entries=self.fighters.setdefault(name,{});self.codes=self.fighter_codes.setdefault(name,{})
 def add(self,events,origin):
  if not events:return 0
  key=tuple((max(0,t-origin),begin,end) for t,cmd,begin,end in sorted(set(events)))
  encoded=self.encode(key)
  if encoded in self.codes:return self.codes[encoded]
  free=next((v for v in range(1,128) if v not in RESERVED and v not in self.entries),None)
  if free is None:raise ValueError(f'{self.current}: immutable arcade cues exceed seven-bit requests')
  if encoded not in self.locations:self.locations[encoded]=len(self.payload);self.payload.extend(encoded)
  self.entries[free]=dict(offset=self.locations[encoded],bytes=len(encoded),events=[dict(tick=max(0,t-origin),command=cmd,start=begin,end=end) for t,cmd,begin,end in sorted(set(events))])
  self.codes[encoded]=free;return free

# A delay above 255 fields starts the cue earlier; its own timing keeps the rest.
def owners(folder,span=400):
 result=[]
 for line in (folder/'sound-owners.txt').read_text().splitlines():
  field,actor,address,value,mask=line.split();elapsed=int(field)-2500
  if elapsed>=0 and int(value,16)&255:result.append((elapsed//span+1,elapsed%span,int(value,16)&255,int(actor,16)))
 return result

def owner_of(event,case,rows):
 t,command,begin,end=event
 found=[v for v in rows if v[0]==case and v[2]==command and 0<=t-v[1]<=3]
 return min(found,key=lambda v:t-v[1])[3] if found else None

def export(directory,roster,encode,out):
 reference=out/'combo-reference.json'
 if not reference.exists():return '',None
 proof=json.loads(reference.read_text());base=Path(__file__).resolve().parents[1]/'build/parity-combat-systems'
 cues=Cues(encode);lookup=[];alternate_lookup=[];details={}
 for name,_ in roster:
  cues.fighter(name);report=[]
  folders={'combo-prefixes':Path(proof[name].get('directory',base/'combo-prefixes-v2'/name)),'combo-starters':base/'combo-starters'/name}
  spans={k:int((p/'capture-fields.txt').read_text()) if (p/'capture-fields.txt').exists() else 400 for k,p in folders.items()}
  calls={k:samples(p/'sound.txt',spans[k]) for k,p in folders.items()};owned={k:owners(p,spans[k]) for k,p in folders.items()}
  def node_sound(node):
   if node.get('available') is False:return [0]*8
   recovery=node['action']==0x2a1;starter=node['action']==0x2a0
   kind='combo-starters' if recovery else 'combo-prefixes';case=node['case'];start,end=node['start'],node['end']
   events=[v for v in calls[kind][case] if start-1<=v[0]<end+2]
   hit_ticks=[v['tick'] for v in node['contacts']]
   def cast(event):
    if owner_of(event,case,owned[kind])!=0x103c00:return False
    if event[1] in ATTACK_VOICES[name]:return True
    return event[1] not in IMPACTS or not any(abs(event[0]-t)<=3 for t in hit_ticks)
   casting=[v for v in events if cast(v)]
   delay=min(255,max(0,min((v[0] for v in casting),default=start)-start))
   cast_id=cues.add(casting,start+delay)
   impact_ids=[];impacts=[]
   impact_events=events;impact_owner=owned[kind];impact_case=case
   if starter:
    impact_events=calls['combo-starters'][1];impact_owner=owned['combo-starters'];impact_case=1
   for tick in hit_ticks:
    selected=[v for v in impact_events if abs(v[0]-tick)<=3 and v[1] in IMPACTS and
              not(v[1] in ATTACK_VOICES[name] and owner_of(v,impact_case,impact_owner)==0x103c00)]
    impact_ids.append(cues.add(selected,tick-2));impacts.append(selected)
   assert len(impact_ids)<=6
   report.append(dict(action=node['action'],case=case,directory=str(folders[kind]),cast=cast_id,delay=delay,impacts=impact_ids,cast_events=casting,impact_events=impacts))
   return [cast_id,delay,*impact_ids,*([0]*(6-len(impact_ids)))]
  lookup.append([node_sound(node) for node in proof[name]['nodes']]);alternate_lookup.append([node_sound(node) for node in proof[name]['alternate_nodes']]);details[name]=report
 # Nodes 25 and 26 are the second and third standing B, as in the combat bank.
 header='#define SS4_EXTENDED_CUES 1\n#define SS4_COMBO_CUES 1\n'
 table=[rows+alternate for rows,alternate in zip(lookup,alternate_lookup)]
 header+='static const uint8_t ss4_combo_sound[][27][8] FLASH='+json.dumps(table).replace('[','{').replace(']','}')+';\n'
 header+=mechanics(cues,out)
 # The special moves' own cast sounds, in the same per-fighter cue space.
 from samsho4_art_sound import export as export_art_sound
 header+=export_art_sound(cues,roster,out)
 (out/'extended-sound.bin').write_bytes(cues.payload)
 result=dict(fighters=cues.fighters,bytes=len(cues.payload),maximum_cues=max(map(len,cues.fighters.values())),sha256=hashlib.sha256(cues.payload).hexdigest(),combinations=details)
 (out/'combo-sound-reference.json').write_text(json.dumps(result,indent=2)+'\n')
 return header,cues.fighters

def mechanics(cues,out):
 weapon_file=out/'weapon-reference.json';bare_file=out/'unarmed-reference.json'
 if not weapon_file.exists() or not bare_file.exists():return ''
 weapon=json.loads(weapon_file.read_text());bare=json.loads(bare_file.read_text());wtable=[];btable=[];vtable=[];third=[];details={}
 from samsho4_combat import trace,action
 for name,proof in weapon.items():
  cues.fighter(name);cache={};wr=[];br=[]
  def data(folder):
   folder=Path(folder)
   if folder not in cache:
    span=int((folder/'capture-fields.txt').read_text()) if (folder/'capture-fields.txt').exists() else 140 if folder.name=='normals' and name=='haohmaru' else 200 if folder.name=='normals' else 400
    cache[folder]=(samples(folder/'sound.txt',span),owners(folder,span),trace(folder,len({struct.unpack_from('<H',d,n)[0] for d in [(folder/'combat.bin').read_bytes()] for n in range(0,len(d),520)})))
   return cache[folder]
  for entry in proof['actions']:
   calls,owned,_=data(entry['source']);case=entry['case'];start,end=entry['start'],entry['end'];who=0x103c00 if entry['side']==1 else 0x104000
   # Resource routines include voices and the original dropped object's
   # landing. They remain valid after the owner returns to an idle state.
   path=next((p for p in proof['paths'] if p['kind']==entry['kind']),None)
   if path:end=max(end,path['fields'][-1]['tick']+3)
   events=[v for v in calls[case] if start-1<=v[0]<end and (owner_of(v,case,owned)==who or v[1] in IMPACTS)]
   delay=min(255,max(0,min((v[0] for v in events),default=start)-start));wr.append([cues.add(events,start+delay),delay])
  for entry in bare[name]['resources']['attacks']:
   calls,owned,rows=data(entry['directory']);case=entry['case'];hitcase=entry['hit_case'];hitcalls,_,_=data(entry.get('hit_directory',entry['directory']))
   # The exported clip contains only the attacking request; no setup walk,
   # round noise or later opponent attack enters the cue.
   attack=rows[case];states=set(range(0xb0,0xc0)) if len(br)<16 else {0xc2} if len(br)==16 else {0xb3,0xb4,0xb5} if len(br)<20 else {0x250,0x251}
   ages=[r[0] for r in attack if r[0]>=27 and action(r[2]) in states];start,end=min(ages),max(ages)+1
   events=[v for v in calls[case] if start-3<=v[0]<end and owner_of(v,case,owned)==0x103c00 and v[1] not in IMPACTS]
   delay=min(255,max(0,min((v[0] for v in events),default=start)-start));impacts=[]
   # Each contact has its own impact cue. The row holds the first two; the
   # few attacks with a third list it in ss4_bare_third.
   for tick in entry['contacts'][:3]:
    events_hit=[v for v in hitcalls[hitcase] if abs(v[0]-tick)<=3 and v[1] in IMPACTS];impacts.append(cues.add(events_hit,tick-2))
   if len(impacts)>2:third.append([len(wtable),len(br),impacts.pop()])
   guard=0
   if len(br)<12:
    guarded=[v for v in calls.get(33+len(br),[]) if start-1<=v[0]<end+20 and v[1] in IMPACTS];guard=cues.add(guarded,min((e[0] for e in guarded),default=start))
   br.append([cues.add(events,start+delay),delay,*impacts,*([0]*(2-len(impacts))),guard]);assert len(br[-1])==5
  vr=[]
  for victory_folder,final in ((Path(bare[name]['aliases'][next(i for i,r in enumerate(bare[name]['aliases']) if r['primary']==16)]['source']),False),(Path(proof['actions'][0]['source']).parents[1]/'bare-finals'/name,True)):
   calls,owned,cases=data(victory_folder);rows=cases[1]
   death=next(r[0] for p,r in zip(rows,rows[1:]) if r[0]>700 and p[1]>0 and r[1]==0) if final else 40
   start=next(t for t,h,a,b in rows if t>=death and action(a) in (0x8b,0x2ec,0x91,0x93))
   events=[v for v in calls[1] if v[0]>=start-1 and owner_of(v,1,owned)==0x103c00]
   delay=min(255,max(0,min((v[0] for v in events),default=start)-start));vr.append([cues.add(events,start+delay),delay])
  wtable.append(wr);btable.append(br);vtable.append(vr)
  details[name]=dict(weapon=wr,unarmed=br,victory=vr,third={m:c for f,m,c in third if f==len(wtable)-1},cues=len(cues.entries))
 header='#define SS4_WEAPON_CUES 1\n#define SS4_BARE_CUES 1\n'
 # fighter, bare move, third impact cue
 if third:header+='#define SS4_BARE_THIRD 1\nstatic const uint8_t ss4_bare_third[][3] FLASH='+json.dumps(third).replace('[','{').replace(']','}')+';\n'
 for key,table,dim in (('weapon_sound',wtable,'[][9][2]'),('bare_sound',btable,'[][24][5]'),('bare_victory_sound',vtable,'[][2][2]')):header+='static const uint8_t ss4_'+key+dim+' FLASH='+json.dumps(table).replace('[','{').replace(']','}')+';\n'
 (out/'weapon-unarmed-sound-reference.json').write_text(json.dumps(details,indent=2)+'\n')
 return header
