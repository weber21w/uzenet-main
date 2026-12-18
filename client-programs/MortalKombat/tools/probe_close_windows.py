"""Measure late entry into native close strikes, after proximity selection."""
import ctypes as C
import hashlib
import json
import struct
import sys
from pathlib import Path
from capture_reference import capture

R=Path(__file__).resolve().parents[1]
O=R/'build/actors'
fighter=sys.argv[1]
reference=json.loads((O/f'close-probe-{fighter}.json').read_text())
results=[]

def experiment(core,advance,saved,device):
    core.retro_get_memory_data.argtypes=[C.c_uint]
    core.retro_get_memory_data.restype=C.c_void_p
    mem=core.retro_get_memory_data(2)
    def write(offset,value):C.memmove(mem+offset,struct.pack('<H',value&65535),2)
    def word(offset):return int.from_bytes(C.string_at(mem+offset,2),'little')
    for _ in range(180):advance([])
    baseline=C.create_string_buffer(core.retro_serialize_size())
    assert core.retro_serialize(baseline,len(baseline))
    def trial(key,entry,distance=40):
        assert core.retro_unserialize(baseline,len(baseline))
        core.retro_set_controller_port_device(0,device)
        for offset,value in [(0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,482),(0xcc4a,0)]:write(offset,value)
        trace=[]
        idle=word(0xcbb4)
        for t in range(100):
            tick=t-12
            # Keep the initial proximity decision intact, then remove the target
            # before the earliest measured close contact (10 source fields).
            if tick>=4:
                write(0xcc48,word(0xcb48)+(distance if tick>=entry else 200))
                write(0xcc4a,word(0xcb4a))
            advance([key] if 12<=t<16 else [])
            trace.append([word(0xcaf6),word(0xcbb4),word(0xcbb6)])
        return dict(damage=120-min(row[2] for row in trace),
                    contact=next((i-12 for i,row in enumerate(trace) if row[1]!=idle),None),
                    selection_pose=trace[16][0])
    for key in (10,8):
        ref=next(row for row in reference if row['key']==key)
        samples=[dict(entry=entry,**trial(key,entry)) for entry in range(4,ref['recovery']+2)]
        assert all(row['selection_pose']==ref['trace'][4][1] for row in samples),'close selection changed'
        hits=[row for row in samples if row['damage']]
        assert hits and hits[0]['damage']==ref['damage'] and hits[0]['contact']==ref['contact']
        assert not samples[-1]['damage'],'extend late-entry probe'
        last=max(row['entry'] for row in hits)
        assert all(row['damage']==ref['damage'] for row in samples if row['entry']<=last),'non-contiguous window'
        lo=40;hi=160
        assert not trial(key,4,hi)['damage'],'extend close reach probe'
        while hi-lo>1:
            mid=(lo+hi)//2
            if trial(key,4,mid)['damage']:lo=mid
            else:hi=mid
        results.append(dict(key=key,first_contact=ref['contact'],last_entry=last,reach_source_pixels=lo,first_miss_source_pixels=hi,samples=samples))
        print(fighter,key,ref['contact'],last,'reach',lo,flush=True)

state=R/f'build/strikes-{fighter}/final.state'
capture(end=0,start=999999,output='close-window-'+fighter,resume=state,resume_frame=4500,six_button=True,experiment=experiment)
(O/f'close-window-{fighter}.json').write_text(json.dumps(dict(fighter=fighter,source_state_sha256=hashlib.sha256(state.read_bytes()).hexdigest(),records=results),indent=2))
