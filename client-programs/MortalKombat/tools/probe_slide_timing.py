"""Measure slide process waits, motion and contact across both facings/phases."""
import ctypes as C
import hashlib,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED

R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
def experiment(core,advance,saved,device):
    core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p
    memory=core.retro_get_memory_data(2)
    def word(a):return int.from_bytes(C.string_at(memory+a,2),'little')
    def put(a,v):C.memmove(memory+a,struct.pack('<H',v&65535),2)
    for _ in range(180):advance([])
    state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state))
    for facing in (0,1):
        for phase in range(3):
            for mode in ('hit','block','miss'):
                assert core.retro_unserialize(state,len(state))
                for port in (0,1):core.retro_set_controller_port_device(port,device)
                gap=400 if mode=='miss' else 80
                for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442+gap if facing else 442),(0xcb4a,0),(0xcc48,442 if facing else 442+gap),(0xcc4a,0),(0xcc4c,0 if mode=='miss' else 104)):
                    put(a,v)
                trace=[];start=12+phase
                for t in range(140):
                    advance(([7 if facing else 6,8,11] if start<=t<start+5 else []),[5,0] if mode=='block' else [])
                    sp=word(0xca94)
                    trace.append(dict(field=t,dispatch=word(0xcab4),action=word(0xcafc),pose=word(0xcaf6),
                                      x=word(0xcb48),xf=word(0xcb4a),vx=word(0xcb40),vxf=word(0xcb42),
                                      opponent_x=word(0xcc48),opponent_xf=word(0xcc4a),
                                      opponent_dispatch=word(0xcbb4),opponent_action=word(0xcbfc),health=word(0xcbb6),
                                      return_pc=word(sp+60)*65536+word(sp+62),wait=word(sp+2),clock=word(0x8892)))
                damage=120-min(r['health'] for r in trace)
                assert damage=={'hit':10,'block':3,'miss':0}[mode],(facing,phase,mode,damage)
                active=next(t for t in range(start,len(trace)) if trace[t]['dispatch']==0xb770)
                ready=next(t for t in range(active+1,len(trace)) if trace[t]['dispatch']==0xb7ac)
                case=dict(facing=facing,phase=phase,mode=mode,command_field=start,active=active,ready=ready,damage=damage,trace=trace)
                cases.append(case);(O/'native-slide-timing-working.json').write_text(json.dumps(cases,indent=2));print(facing,phase,mode,'active',active,'duration',ready-active,flush=True)
capture(end=0,start=999999,output='native-slide-timing-probe',resume=R/'build/strikes-sub-zero/final.state',six_button=True,experiment=experiment)
provenance=json.loads((R/'build/native-slide-timing-probe/capture.json').read_text())
(O/'native-slide-timing-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,provenance=provenance,cases=cases),indent=2))
