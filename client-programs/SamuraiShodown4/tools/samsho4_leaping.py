"""Original 2e5 leaping pursuit: actor phases, kinematics and samples."""
import copy,json,struct,hashlib
from samsho4_combat import action,long,word,trace,FRAME_BYTES

def add_leaping(exp,directory,name):
 if not hasattr(exp,'leap_lookup'):exp.leap_lookup=[];exp.leap_paths=[];exp.leap_report={}
 old=exp.direct_directory;stable=getattr(exp,'stable_body_palette',False)
 exp.direct_directory=directory;exp.stable_body_palette=True
 cases=trace(directory,4);rows=cases[1]
 start=next(t for t,h,a,b in rows if action(a)==0x2e5)
 apex=next(t for t,h,a,b in rows if long(a,0)==0x46230)
 land=next(t for t,h,a,b in rows if long(a,0)==0x46258)
 finish=next(t for t,h,a,b in rows if t>land and action(a)!=0x2e5)
 wait=next(t for t,h,a,b in rows if long(a,0)==0x46286)
 release=next(t for t,h,a,b in rows if long(a,0)==0x462ac)
 # The two handler fields around the missed wait use the same final record.
 # Do not merge them with the 21 extra wait fields: only those are skipped.
 clips=[];proof=[]
 for lo,hi in ((start,apex),(apex,land),(land,wait),(wait,release),(release,finish)):
  fields=[]
  for t,h,a,b in rows:
   if lo<=t<hi:
    actor=bytearray(a);actor[0x32:0x36]=bytes(4);fields.append(bytes(actor))
  entry=exp.add(fields,motion=False);clips.append(entry)
  first,count=exp.clips[exp.clip_base+entry];raw=exp.frames[first*FRAME_BYTES:(first+count)*FRAME_BYTES]
  proof.append(dict(start=lo,end=hi,clip=entry,poses=[struct.unpack_from('<H',raw,n+1)[0] for n in range(0,len(raw),FRAME_BYTES)],durations=list(raw[::FRAME_BYTES])))
 exp.leap_lookup.append(clips)
 before=next(a for t,h,a,b in rows if t==start-1);initial=long(before,0x32);fraction=initial&65535
 first=next(a for t,h,a,b in rows if t==start)
 gravity=word(exp.p1,0x5adba,True)*256
 first_vy=(long(first,0x42)+0x80000000)%0x100000000-0x80000000
 first_vy-=gravity
 nominal=word(exp.p1,0x5adb8)*256
 # Preserve the executed MVS half-gravity seed and its subpixel starting Y.
 y=[(fraction+first_vy*t+gravity*t*(t-1)//2)//65536 for t in range(1,42)]
 lengths=[]
 for height in range(37):
  h=height*65536+fraction;v=nominal;n=0
  while h>=0:h+=v;v+=gravity;n+=1
  lengths.append(n)
 exp.leap_paths.append(b''.join(struct.pack('<h',v) for v in y+lengths))
 # All source flight fields must agree with the independent ballistic curve.
 for t,h,a,b in rows:
  if start<=t<land-1:
   assert word(a,0x32)==(initial>>16)+y[t-start],(name,t,'ballistic source')
 hits=[r for a,r in zip(cases[2],cases[2][1:]) if r[1]<a[1]];assert len(hits)==1
 raw=[int(v,16) for c,pc,v,p,target in (line.split() for line in (directory/'damage.txt').read_text().splitlines()) if c=='2' and pc=='44f0e' and target=='108612'];assert len(raw)==1
 exp.leap_report[name]=dict(state=0x2e5,start=start,apex=apex,land=land,finish=finish,miss_wait=release-wait,raw=raw[0],damage=252-hits[0][1],maximum_target_delta=word(exp.p1,0x5adbc),maximum_start_height=36,initial_y=initial,first_velocity=first_vy,gravity=gravity,nominal_velocity=nominal,relative_heights=y,flight_lengths=lengths,clips=proof,trace_sha256=hashlib.sha256((directory/'combat.bin').read_bytes()).hexdigest(),position_quantization='Existing jump points keep whole arcade Y units. Later start heights reuse this executed fractional seed, within one original Y unit of an otherwise identical subpixel start.')
 exp.direct_directory=old;exp.stable_body_palette=stable

def export_leap_sound(directory,roster,encode_events,out):
 from samsho4_sound import samples
 refs=json.loads((out/'leaping-reference.json').read_text());payload=bytearray();locations={};result={}
 for name,_ in roster:
  folder=directory/'leaping'/name;proof=refs[name];owners=[]
  for line in (folder/'sound-owners.txt').read_text().splitlines():
   field,actor,address,value,mask=line.split();elapsed=int(field)-2500
   if elapsed>=0 and int(value,16)&255:owners.append((elapsed//400+1,elapsed%400,int(value,16)&255,int(actor,16)))
  def caster(event):
   t,command,begin,end=event
   matches=[v for v in owners if v[0]==1 and v[2]==command and 0<=t-v[1]<=3]
   return bool(matches and min(matches,key=lambda v:t-v[1])[3]==0x103c00)
  events=[v for v in samples(folder/'sound.txt',400)[1] if proof['start']<=v[0]<proof['finish'] and caster(v)]
  phases=[]
  for lo,hi in ((proof['start'],proof['land']),(proof['land'],proof['finish'])):
   group=[v for v in events if lo<=v[0]<hi]
   if not group:phases.append(None);continue
   encoded=encode_events(tuple((t-lo,begin,end) for t,command,begin,end in group))
   if encoded not in locations:locations[encoded]=len(payload);payload.extend(encoded)
   phases.append(dict(offset=locations[encoded],bytes=len(encoded),events=[dict(tick=t-lo,command=cmd,start=begin,end=end) for t,cmd,begin,end in group]))
  result[name]=phases
 (out/'leap-sound.bin').write_bytes(payload)
 return result
