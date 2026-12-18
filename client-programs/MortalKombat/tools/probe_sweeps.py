"""Measure real selected attackers' sweeps, delayed entry and victim voices."""
import ctypes as C,hashlib,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
from capture_mechanics import FIGHTERS
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
(O/'sweep-parity-opt').mkdir(exist_ok=True)
for name in FIGHTERS:
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
  def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for _ in range(180):advance([])
  state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state))
  def trial(distance=56,delay=None,phase=0,block=False,buttons=(6,8)):
   assert core.retro_unserialize(state,len(state))
   for p in (0,1):core.retro_set_controller_port_device(p,1)
   for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,442+(200 if delay is not None else distance)),(0xcc4a,0)):put(a,v)
   trace=[];start=12+phase
   for t in range(100):
    if delay is not None and t==start+delay:put(0xcc48,word(0xcb48)+distance);put(0xcc4a,word(0xcb4a))
    picture=advance(list(buttons) if start<=t<start+4 else [],[5,0] if block else [])
    if name==FIGHTERS[0] and distance==56 and delay is None and phase==0 and t==start+15 and not block:picture.save(O/'sweep-parity-opt'/('control-'+'-'.join(map(str,buttons))+'.png'))
    trace.append(dict(field=t-start,attacker_id=word(0xcb80),victim_id=word(0xcc80),health=word(0xcbb6),dispatch=word(0xcab4),action=word(0xcafc),x=word(0xcb48),victim_dispatch=word(0xcbb4),victim_action=word(0xcbfc),victim_x=word(0xcc48),victim_y=word(0xcc4c),sound=word(0xfa32),bank=word(0xfa58)))
   hits=[r for r in trace if r['health']<120];damage=120-min(r['health'] for r in trace)
   events=[r for i,r in enumerate(trace) if i and (r['sound'],r['bank'])!=(trace[i-1]['sound'],trace[i-1]['bank'])]
   reaction=next((r['field'] for r in trace if r['field']>=0 and r['victim_dispatch']!=trace[start-1]['victim_dispatch']),None)
   return dict(damage=damage,contact=hits[0]['field'] if hits else None,reaction=reaction,trace=trace,events=events)
  if name==FIGHTERS[0]:
   controls=[]
   for buttons in ((6,8),(7,8),(6,11),(7,11),(8,)):
    h=trial(buttons=buttons);controls.append(dict(buttons=buttons,**h));print('controls',buttons,h['damage'],h['contact'],[(r['field'],r['sound']) for r in h['events']],flush=True)
   (O/'sweep-parity-opt/controls.json').write_text(json.dumps(controls,indent=2))
  hits=[dict(distance=d,damage=trial(d)['damage']) for d in range(24,113,8)];lo=max(r['distance'] for r in hits if r['damage']);hi=lo+8
  assert hi<=120,(name,'extend reach')
  while hi-lo>1:
   mid=(lo+hi)//2
   if trial(mid)['damage']:lo=mid
   else:hi=mid
  phases=[]
  for phase in range(3):
   hit=trial(min(56,lo-4),phase=phase);assert hit['damage']>0,(name,phase,'no sweep hit')
   early=0;late=64;assert not trial(min(56,lo-4),delay=late,phase=phase)['damage']
   while late-early>1:
    mid=(late+early)//2
    if trial(min(56,lo-4),delay=mid,phase=phase)['damage']:early=mid
    else:late=mid
   (O/'sweep-parity-opt/diagnostic.json').write_text(json.dumps(dict(fighter=name,phase=phase,hit=hit),indent=2))
   voice=next((r for r in hit['events'] if r['field']>=0 and r['sound'] in (18,48,53)),None)
   phases.append(dict(phase=phase,contact=hit['contact'],reaction=hit['reaction'],last_entry=early,damage=hit['damage'],voice_field=voice['field'] if voice else None,voice_id=voice['sound'] if voice else None,trace=hit['trace']))
  blocked=trial(min(56,lo-4),block=True);miss=trial(200)
  c=dict(fighter=name,state_sha256=hashlib.sha256((R/f'build/strikes-{name}/final.state').read_bytes()).hexdigest(),reach_source_pixels=lo,first_miss_source_pixels=hi,samples=hits,phases=phases,block=blocked,miss=miss);cases.append(c)
  print(name,lo,[(r['contact'],r['last_entry'],r['voice_id']) for r in phases],flush=True)
 capture(end=0,start=0 if name==FIGHTERS[0] else 999999,every=1,output='sweep-probe-'+name,resume=R/f'build/strikes-{name}/final.state',experiment=experiment)
(O/'sweep-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,method='Unpatched ROM; selected P1 attacks with three-button controllers, source-pixel reach bisection and delayed target entry, three input phases, crouch block and miss controls',cases=cases),indent=2))
