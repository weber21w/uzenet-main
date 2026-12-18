"""Capture selected P1 victims of real P2 slides, including source world X.

The source adds camera delta to AB9A and subtracts it from both actor roots
at ROM $1260c/$1261a/$12624. Thus actor X + AB9A is camera independent.
"""
import ctypes as C
import hashlib,json,struct,sys
from pathlib import Path
from capture_reference import capture,EXPECTED

R=Path(__file__).resolve().parents[1];O=R/'build/actors'
fighters=json.loads((O/'assets.json').read_text())['fighters'];cases=[];provenance=[];blocks='--block' in sys.argv
for f,name in enumerate(fighters):
    folder='native-slide-victim-'+name+('-block' if blocks else '')
    def experiment(core,advance,saved,device):
        core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p
        memory=core.retro_get_memory_data(2)
        def word(a):return int.from_bytes(C.string_at(memory+a,2),'little')
        def put(a,v):C.memmove(memory+a,struct.pack('<H',v&65535),2)
        for _ in range(180):advance([])
        assert word(0xcb80)==[0,1,5,6,2,3,4][f] and word(0xcc80)==5
        base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
        for facing in (0,1):
            for phase in range(3):
                for lethal in ((False,True) if facing==phase==0 and not blocks else (False,)):
                    assert core.retro_unserialize(base,len(base))
                    for port in (0,1):core.retro_set_controller_port_device(port,device)
                    for a,v in ((0xcab6,1 if lethal else 120),(0xcbb6,120),(0xcb48,522 if facing else 442),(0xcb4a,0),(0xcc48,442 if facing else 522),(0xcc4a,0)):
                        put(a,v)
                    trace=[];snapshots={};start=12+phase;canonical=not facing and not phase
                    for t in range(160):
                        advance([5,0] if blocks else [],([6 if facing else 7,8,11] if start<=t<start+5 else []))
                        sp=word(0xca94);asp=word(0xcb94)
                        row=dict(field=t,health=word(0xcab6),dispatch=word(0xcab4),pose=word(0xcaf6),action=word(0xcafc),
                                 x=word(0xcb48),xf=word(0xcb4a),y=word(0xcb4c),yf=word(0xcb4e),
                                 vx=word(0xcb40),vxf=word(0xcb42),vy=word(0xcb44),vyf=word(0xcb46),
                                 floor_y=word(0xcafe),camera=word(0xab9a),opponent_x=word(0xcc48),opponent_xf=word(0xcc4a),
                                 opponent_action=word(0xcbfc),return_pc=word(sp+60)*65536+word(sp+62),wait=word(sp+2),
                                 attacker_return_pc=word(asp+60)*65536+word(asp+62),attacker_wait=word(asp+2),
                                 main_clock=word(0x8882),video_clock=word(0x8892))
                        trace.append(row)
                        if canonical:
                            state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state));snapshots[t]=state.raw
                    assert any(r['opponent_action']==0x116 for r in trace)
                    contact=next(t for t in range(start,len(trace)) if trace[t]['health']<(1 if lethal else 120))
                    damage=(1 if lethal else 120)-min(r['health'] for r in trace)
                    assert damage==(3 if blocks else 1 if lethal else 10),(name,facing,phase,lethal,damage)
                    ready=None if lethal or blocks else next(t for t in range(contact+1,len(trace)-7) if all(r['dispatch']==0xb7ac for r in trace[t:t+8]))
                    (O/'native-slide-recovery-working.json').write_text(json.dumps(dict(fighter=name,facing=facing,phase=phase,lethal=lethal,trace=trace),indent=2))
                    ground=None if blocks else next(t for t in range(contact+2,len(trace)) if trace[t]['y']==trace[t]['floor_y'] and trace[t]['yf']==0 and any(r['y']<r['floor_y'] for r in trace[contact:t]))
                    terminal=next((t for t in range(ground,len(trace)) if trace[t]['return_pc']==0x8432),None) if lethal else None
                    assert not lethal or terminal is not None
                    attacker_ready=next((t for t in range(contact+1,len(trace)) if trace[t]['opponent_action']==0x303),None)
                    assert lethal or attacker_ready is not None
                    frames=[]
                    if canonical:
                        dest=R/'build'/(folder+('-lethal' if lethal else ''));dest.mkdir(exist_ok=True);offset=16+65536+8192+1+4+16
                        for t in range(contact-1,attacker_ready+1 if blocks else terminal+8 if lethal else ready):
                            state=snapshots[t];assert state[:16]==b'GENPLUS-GX 1.7.6'
                            vdp=state[offset:offset+66848]
                            (dest/f'{t:06}.vdp').write_bytes(vdp);(dest/f'{t:06}.wram').write_bytes(state[16:65552])
                            frames.append(dict(field=t,vdp_sha256=hashlib.sha256(vdp).hexdigest()))
                    cases.append(dict(fighter=name,facing=facing,phase=phase,lethal=lethal,blocked=blocks,attacker_ready=attacker_ready,folder=dest.name if canonical else None,
                                      command_field=start,contact=contact,ready=ready,ground=ground,terminal=terminal,damage=damage,trace=trace,frames=frames))
                    print(name,facing,phase,'lethal' if lethal else 'hit',contact,ground,ready,flush=True)
    capture(end=0,start=999999,output=folder,resume=R/f'build/strikes-{name}/final.state',six_button=True,experiment=experiment)
    provenance.append(json.loads((R/'build'/folder/'capture.json').read_text()))
(O/('native-slide-block-reference.json' if blocks else 'native-slide-recovery-reference.json')).write_text(json.dumps(dict(source_sha256=EXPECTED,
    world_x='(actor_x + signed_word_AB9A)*65536 + actor_x_fraction',camera_rebase_rom_offsets=[0x1260c,0x1261a,0x12624],
    provenance=provenance,cases=cases),indent=2))
