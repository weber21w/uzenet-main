"""Controlled native-ROM hit/reach experiments, independent of sprite extents."""
import argparse,concurrent.futures,ctypes as C,hashlib,json,struct,subprocess,sys
from pathlib import Path
from capture_reference import capture
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
FIGHTERS=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']
KEYS=[[10],[1],[11],[8],[5,10],[6,11],[5,11],[5,8]]
parser=argparse.ArgumentParser();parser.add_argument('--fighter',default='all');args=parser.parse_args()
results=[]
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p
 memory=core.retro_get_memory_data(2);assert memory
 assert C.string_at(memory,65536)==saved[16:16+65536]
 # Extraction savestates may still contain a previous hit's delayed health
 # drain or recovery. Settle those before freezing the repeatable baseline.
 for _ in range(180):advance([])
 baseline=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(baseline,len(baseline));saved=baseline.raw
 def write(offset,value):C.memmove(memory+offset,struct.pack('<H',value&65535),2)
 def word(offset):return int.from_bytes(C.string_at(memory+offset,2),'little')
 def trial(kind,distance,delay=None):
  state=C.create_string_buffer(saved,len(saved));assert core.retro_unserialize(state,len(saved))
  core.retro_set_controller_port_device(0,device)
  for o,v in [(0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,442+(200 if delay is not None else distance)),(0xcc4a,0)]:write(o,v)
  health=[];reactions=[];animations=[];idle=word(0xcbb4)
  for t in range(88):
   if delay is not None and t==12+delay:
    write(0xcc48,word(0xcb48)+distance);write(0xcc4a,word(0xcb4a))
   keys=KEYS[kind] if 12<=t<16 else ([5] if 5 in KEYS[kind] and t<60 else [])
   advance(keys);health.append(word(0xcbb6));reactions.append(word(0xcbb4)!=idle);animations.append(word(0xcaf6))
  return dict(damage=120-min(health),first_contact=next((i-12 for i,h in enumerate(reactions) if h),None),first_health_drain=next((i-12 for i,h in enumerate(health) if h<120),None),animation_words=sorted(set(animations)))
 for kind in range(8):
  samples=[dict(distance=d,**trial(kind,d)) for d in range(24,113,8)]
  hits=[s for s in samples if s['damage']>0]
  if not hits:
   results.append(dict(kind=kind,error='No measured hits',samples=samples));continue
  lo=max(s['distance'] for s in hits);hi=lo+8
  assert hi<=120,('extend reach probe',kind,lo)
  while hi-lo>1:
   mid=(lo+hi)//2
   if trial(kind,mid)['damage']:lo=mid
   else:hi=mid
  # Point-blank punches/kicks become different moves in the source. Probe the
  # normal move outside that proximity threshold instead of conflating them.
  close=min(56,lo-4);contact=trial(kind,close);early=0;late=64
  assert contact['damage']>0 and not trial(kind,close,late)['damage']
  while late-early>1:
   mid=(early+late)//2
   if trial(kind,close,mid)['damage']:early=mid
   else:late=mid
  result=dict(kind=kind,reach_source_pixels=lo,first_miss_source_pixels=hi,close_distance=close,first_contact_field=contact['first_contact'],last_entry_field=early,native_damage=contact['damage'],samples=samples)
  results.append(result);print(args.fighter,kind,lo,contact['first_contact'],early,contact['damage'],flush=True)
if args.fighter=='all':
 def run(f):subprocess.run([sys.executable,__file__,'--fighter',f],check=True,cwd=R)
 with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:list(pool.map(run,FIGHTERS))
else:
 capture(end=0,start=999999,output='contact-probe-'+args.fighter,resume=R/f'build/strikes-{args.fighter}/final.state',resume_frame=4500,six_button=True,experiment=experiment)
 (O/f'contact-probe-{args.fighter}.json').write_text(json.dumps(dict(fighter=args.fighter,source_state_sha256=hashlib.sha256((R/f'build/strikes-{args.fighter}/final.state').read_bytes()).hexdigest(),method='Health changes after controlled attacks; reach bisection and late opponent entry; no sprite-extent inference',results=results),indent=2))
