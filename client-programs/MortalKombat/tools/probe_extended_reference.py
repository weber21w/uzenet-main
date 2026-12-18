"""Verify extended read-only CPU observation against complete native save states."""
import ctypes as C
import hashlib,json,os,struct,zlib
from pathlib import Path
from capture_reference import capture,EXPECTED
from reference_trace import ReferenceTrace,normalized_state
R=Path(__file__).resolve().parents[1];O=R/'build/actors';V=R/'tools/vendor'
baseline=[];digests=[];events=[];provenance=[];traces=[];offsets=()
watch=(0x4944,0x4980,0x49e4,0x49f2,0x93fe,0x9412,0x9416,0x948c,0x9534,
       0x9584,0x95da,0x9602,0x962a,0x1fad24,0x1fad5c,0x1fade2,0x281c20)
for hooked in (False,True):
    path=V/('genesis_trace_extended_libretro.so' if hooked else 'genesis_plus_gx_libretro.so')
    os.environ['MK_REFERENCE_CORE']=str(path)
    def experiment(core,advance,saved,device):
        global offsets
        core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p
        mem=core.retro_get_memory_data(2)
        def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
        def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
        for _ in range(180):advance([])
        base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
        for case,(hp,jump) in enumerate(((120,None),(120,28),(1,28))):
            assert core.retro_unserialize(base,len(base))
            for port in (0,1):core.retro_set_controller_port_device(port,device)
            for a,v in ((0xcab6,120),(0xcbb6,hp),(0xcb48,442),(0xcb4a,0),(0xcc48,582),(0xcc4a,0)):put(a,v)
            observer=ReferenceTrace(core,pcs=watch,writes=((0xcbb6,0xcbb9),(0xab26,0xab2d))) if hooked else None
            trace=[]
            for field in range(150):
                if observer:observer.clear()
                keys=[7] if 12<=field<17 else [6] if 18<=field<28 else []
                if 24<=field<28:keys.append(10)
                advance(keys,[4] if jump is not None and jump<=field<jump+3 else [])
                row=dict(field=field,hp=word(0xcbb6),pending=word(0xcbb8),lethal=word(0xab28),
                         x=word(0xcb48),xf=word(0xcb4a),y=word(0xcb4c),yf=word(0xcb4e),
                         pose=word(0xcaf6),dispatch=word(0xcab4),target_y=word(0xcc4c),
                         video=word(0x8892),camera=word(0xab9a))
                trace.append(row)
                if observer:
                    assert row==traces[case][field],('Observation changed native trace',case,field)
                    core.retro_mk_state_pointer_offsets.restype=C.c_void_p
                    assert core.retro_mk_state_pointer_count()==56
                    offsets=struct.unpack('<56I',C.string_at(core.retro_mk_state_pointer_offsets(),224))
                    expected=bytearray(zlib.decompress(baseline[case*150+field]))
                    for a in offsets:expected[a:a+C.sizeof(C.c_void_p)]=bytes(C.sizeof(C.c_void_p))
                    observed=normalized_state(core)
                    assert expected==observed,('Observation changed emulated state',case,field,
                        [(i,a,b) for i,(a,b) in enumerate(zip(expected,observed)) if a!=b][:12])
                    digests.append(hashlib.sha256(observed).hexdigest())
                    events.append(dict(case=case,field=field,records=observer.rows()))
                else:
                    state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state))
                    baseline.append(zlib.compress(state.raw))
            if observer:observer.stop()
            else:traces.append(trace)
    folder='native-extended-observer-'+('hooked' if hooked else 'baseline')
    capture(end=0,start=999999,output=folder,resume=R/'build/strikes-sonya/final.state',six_button=True,experiment=experiment)
    provenance.append(json.loads((R/'build'/folder/'capture.json').read_text()))
os.environ.pop('MK_REFERENCE_CORE',None)
meta=json.loads((V/'genesis-trace-extended-build.json').read_text())
for key,hashkey in (('binary','sha256'),('source_archive','source_archive_sha256')):
    assert hashlib.sha256((V/meta[key]).read_bytes()).hexdigest()==meta[hashkey]
report=dict(passed=True,source_sha256=EXPECTED,fields=len(digests),cases=3,
            instrumented_core_state_identical=True,excluded_host_pointer_offsets=offsets,
            host_pointer_bytes=C.sizeof(C.c_void_p),state_sha256=digests,
            provenance=provenance,observer_build=meta,trace=traces,events=events)
(O/'native-extended-observer-reference.json').write_text(json.dumps(report,indent=2))
print('Verified all',len(digests),'complete native states; only the 56 declared host pointers excluded')
