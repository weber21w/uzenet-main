"""Measure contact holds independently of sprite repetition or rendering stalls."""
import ctypes as C,json,struct,sys,subprocess,concurrent.futures
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
fighters=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']
fighter=sys.argv[1] if len(sys.argv)>1 else 'all'
if fighter=='all':
 def child(name):subprocess.run([sys.executable,__file__,name],check=True)
 with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:list(pool.map(child,fighters))
 reports=[json.loads((O/f'hitstop-{name}-reference.json').read_text()) for name in fighters]
 (O/'hitstop-reference.json').write_text(json.dumps(dict(rom_sha256=EXPECTED,high_kick_contact_wait_ticks=18,contact_wait_pc='0x7c2e',runtime_status='Standing HK attacker wait integrated; shared scheduler and other move-specific waits remain incomplete',columns=reports[0]['columns'],cases=[case for report in reports for case in report['cases']]),indent=2))
 sys.exit(0)
assert fighter in fighters
results=[]
def experiment(core,advance,saved,device):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
 def word(o):return int.from_bytes(C.string_at(mem+o,2),'little')
 def write(o,v):C.memmove(mem+o,struct.pack('<H',v),2)
 for _ in range(180):advance([])
 state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state));baseline=state.raw
 for key in (10,11):
  for phase in range(3):
   for mode in ('miss','hit','block'):
    state=C.create_string_buffer(baseline,len(baseline));assert core.retro_unserialize(state,len(state))
    for port in (0,1):core.retro_set_controller_port_device(port,device)
    for o,v in [(0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,642 if mode=='miss' else 498),(0xcc4a,0)]:write(o,v)
    trace=[]
    for t in range(100):
     advance([key] if 12+phase<=t<16+phase else [],[0] if mode=='block' else [])
     sp=word(0xca94);pc=word(sp+60)*65536+word(sp+62)
     trace.append([word(o) for o in (0xcab4,0xcaf6,0xcbb4,0xcbb6,0xcb48,0xcc48,0x8882,0x8892)]+[pc,word(sp+2)])
    trace=trace[12+phase:];start=next(t for t,r in enumerate(trace) if r[0]==0xb770)
    ready=next(t for t in range(start+1,len(trace)) if trace[t][0] in (0xb7ac,0xb798))
    results.append(dict(fighter=fighter,key=key,phase=phase,mode=mode,recovery=ready,damage=120-min(r[3] for r in trace),trace=trace))
    print(key,phase,mode,ready,results[-1]['damage'],flush=True)
capture(end=0,start=999999,output='hitstop-probe-'+fighter,resume=R/f'build/strikes-{fighter}/final.state',six_button=True,experiment=experiment)
for case in results:
 holds=[row[9] for row in case['trace'] if row[8]==0x7c2e]
 assert (max(holds)==18 if holds else False)==(case['key']==11 and case['mode']!='miss')
(O/f'hitstop-{fighter}-reference.json').write_text(json.dumps(dict(rom_sha256=EXPECTED,high_kick_contact_wait_ticks=18,contact_wait_pc='0x7c2e',runtime_status='Standing HK attacker wait integrated; shared scheduler and other move-specific waits remain incomplete',columns=['attacker_dispatch','attacker_pose','victim_dispatch','victim_health','attacker_x','victim_x','last_main_loop_field','video_field','attacker_return_pc','attacker_wait_ticks'],cases=results),indent=2))
