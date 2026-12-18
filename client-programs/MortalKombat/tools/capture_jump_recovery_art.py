"""Recapture diagonal-kick frames only after reproducing every saved trace word.

Uses the original controller experiment and immutable initial save states.
Outputs are separate from the historical reference folders.
"""
import ctypes as C
import hashlib,json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED

R=Path(__file__).resolve().parents[1];O=R/'build/actors'
reference=json.loads((O/'jump-reaction-reference.json').read_text())
assert reference['source_sha256']==EXPECTED
results=[]
for case in reference['cases']:
    fighter=case['fighter'];folder='native-jump-recovery-'+fighter
    def experiment(core,advance,saved,device):
        core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p
        mem=core.retro_get_memory_data(2)
        def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
        def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
        for _ in range(180):advance([])
        for port in (0,1):core.retro_set_controller_port_device(port,device)
        for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,582),(0xcc4a,0)):put(a,v)
        snapshots={};pictures={};trace=[]
        for t in range(170):
            picture=advance([],([4,6] if t<4 else [])+([11] if 32<=t<36 else []))
            sp=word(0xcb94)
            row=[word(a) for a in (0xcab4,0xcaf6,0xcab6,0xcb48,0xcb4a,0xcb4c,0xcb4e,0xcc48,0xcc4a,0xcbb4,0xcbf6,0xcc4c)]+[word(sp+60)*65536+word(sp+62),word(sp+2)]
            assert row==case['trace'][t],('native trace mismatch',fighter,t,row,case['trace'][t])
            trace.append(row)
            if case['contact']<=t<case['ready']:
                state=C.create_string_buffer(core.retro_serialize_size())
                assert core.retro_serialize(state,len(state))
                assert state.raw[:16]==b'GENPLUS-GX 1.7.6'
                snapshots[t]=state.raw;pictures[t]=picture.copy()
        directory=R/'build'/folder;offset=16+65536+8192+1+4+16
        hashes=[]
        for t,state in snapshots.items():
            vdp=state[offset:offset+1024+65536+128+128+32]
            (directory/f'{t:06}.vdp').write_bytes(vdp)
            (directory/f'{t:06}.wram').write_bytes(state[16:16+65536])
            pictures[t].save(directory/f'{t:06}.png')
            hashes.append(dict(field=t,vdp_sha256=hashlib.sha256(vdp).hexdigest()))
        result=dict(fighter=fighter,folder=folder,contact=case['contact'],ready=case['ready'],
                    trace_words_verified=len(trace)*len(trace[0]),frames=hashes)
        results.append(result);print(fighter,'exact native trace; captured',len(hashes),'fields',flush=True)
    capture(end=0,start=0,output=folder,resume=R/f'build/strikes-{fighter}/final.state',six_button=True,experiment=experiment)
    results[-1]['provenance']=json.loads((R/'build'/folder/'capture.json').read_text())
(O/'native-jump-recovery-captures.json').write_text(json.dumps(dict(source_sha256=EXPECTED,cases=results),indent=2))
