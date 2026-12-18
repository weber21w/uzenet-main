"""Real simultaneous inputs, native sound arbitration, full-state/audio equivalence.

Initial health and roots are controlled setup. Every later attack/jump uses
controller input. Observers only read CPU registers and work RAM.
"""
import ctypes as C
import hashlib,json,os,struct,zlib
from pathlib import Path
from capture_reference import capture,EXPECTED
from reference_trace import ReferenceTrace,normalized_state
R=Path(__file__).resolve().parents[1];O=R/'build/actors';V=R/'tools/vendor'
plans=[('p1-jump',4,12,None,None),('p2-jump',None,None,4,12),
       ('both-jump',4,12,4,12),('p1-first-jump',4,12,4,13),
       ('p2-first-jump',4,13,4,12),('p1-earlier-jump',4,12,4,18),
       ('p2-earlier-jump',4,18,4,12),('both-hp',10,12,10,12),
       ('both-hk',11,12,11,12),('p1-first-hp',10,12,10,13)]
pcs=(0x1fad24,0x1fad4c,0x1fad5c,0x1fad84,0x1fade2,0x281c20,
     0x1fada6,0x1fadb4,0x1fadbe,0x1fadcc,0x1faf44)
base_states=[];traces=[];events=[];digests=[];provenance=[];offsets=()
for hooked in (False,True):
    os.environ['MK_REFERENCE_CORE']=str(V/('genesis_trace_extended_libretro.so' if hooked else 'genesis_plus_gx_libretro.so'))
    def experiment(core,advance,saved,device):
        global offsets
        core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p
        mem=core.retro_get_memory_data(2)
        def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
        def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
        for _ in range(180):advance([])
        base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
        for case,(name,k0,t0,k1,t1) in enumerate(plans):
            assert core.retro_unserialize(base,len(base))
            for port in (0,1):core.retro_set_controller_port_device(port,device)
            gap=56 if 'hp' in name or 'hk' in name else 140
            for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,442+gap),(0xcc4a,0)):put(a,v)
            observer=ReferenceTrace(core,pcs=pcs,writes=((0xfa32,0xfa33),(0xfad8,0xfad9),(0xfa4a,0xfa4b),(0xab7c,0xab7d))) if hooked else None
            trace=[]
            for field in range(110):
                if observer:observer.clear()
                advance([k0] if k0 is not None and t0<=field<t0+3 else [],
                        [k1] if k1 is not None and t1<=field<t1+3 else [])
                row=dict(field=field,p1_hp=word(0xcab6),p2_hp=word(0xcbb6),
                         p1_pending=word(0xcab8),p2_pending=word(0xcbb8),
                         pcm=word(0xfa32),pcm_priority_enabled=word(0xfad8)>>8,
                         fm_effect=word(0xfa4a),fm_request=word(0xab7c),
                         p1_action=word(0xcafc),p2_action=word(0xcbfc))
                trace.append(row)
                if observer:
                    assert row==traces[case]['trace'][field],('Sound observer changed gameplay',case,field)
                    core.retro_mk_state_pointer_offsets.restype=C.c_void_p
                    assert core.retro_mk_state_pointer_count()==56
                    offsets=struct.unpack('<56I',C.string_at(core.retro_mk_state_pointer_offsets(),224))
                    expected=bytearray(zlib.decompress(base_states[case*110+field]))
                    for a in offsets:expected[a:a+C.sizeof(C.c_void_p)]=bytes(C.sizeof(C.c_void_p))
                    observed=normalized_state(core);assert expected==observed,('Sound observer changed full state',case,field)
                    digests.append(hashlib.sha256(observed).hexdigest())
                    records=[e for e in observer.rows() if e['pc'] in pcs or (e['kind'] and e['address']&65535 in (0xfa32,0xfad8,0xfa4a,0xab7c))]
                    if records:events.append(dict(case=case,field=field,records=records))
                else:
                    state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state))
                    base_states.append(zlib.compress(state.raw))
            if observer:observer.stop()
            else:traces.append(dict(name=name,p1_buttons=k0,p1_start=t0,p2_buttons=k1,p2_start=t1,audio_start_field=180+case*110,trace=trace))
            print('observed' if hooked else 'baseline',name,'damage',120-trace[-1]['p1_hp'],120-trace[-1]['p2_hp'],flush=True)
    folder='native-audio-priority-'+('hooked' if hooked else 'baseline')
    capture(end=0,start=0,output=folder,resume=R/'build/strikes-sonya/final.state',six_button=True,audio=True,experiment=experiment)
    provenance.append(json.loads((R/'build'/folder/'capture.json').read_text()))
os.environ.pop('MK_REFERENCE_CORE',None)
audio=[]
for folder in ('native-audio-priority-baseline','native-audio-priority-hooked'):
    audio.append((R/'build'/folder/'audio.pcm').read_bytes())
assert audio[0]==audio[1],'Observation changed native audio samples'
rom=next((R/'assets').glob('*.md')).read_bytes()
report=dict(passed=True,source_sha256=EXPECTED,complete_state_equivalence_fields=len(digests),
            excluded_host_pointer_offsets=offsets,host_pointer_bytes=C.sizeof(C.c_void_p),
            instrumented_core_state_identical=True,native_audio_byte_identical=True,
            audio_sha256=hashlib.sha256(audio[0]).hexdigest(),audio_bytes=len(audio[0]),
            state_sha256=digests,provenance=provenance,cases=traces,events=events,
            pcm_priority_bytes=rom[0x1fadce:0x1fadce+128].hex(),
            fm_priority_bytes=rom[0x1fad94:0x1fada6].hex())
(O/'native-audio-priority-reference.json').write_text(json.dumps(report,indent=2))
print('Verified',len(digests),'complete native states and',len(audio[0]),'audio bytes')
