"""Compare an observation-only CPU hook build with the pinned reference core."""
import ctypes as C,hashlib,json,os,struct,zlib
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';baseline=[];states=[];events=[];traces=[];provenance=[];pointer_offsets=[]
reference=json.loads((O/'native-torpedo-clock-reference.json').read_text());case=next(c for c in reference['cases'] if (c['fighter'],c['root'],c['facing'],c['phase'],c['hp'])==(2,582,0,0,120))
keys=('kind','pc','address','value','cycles','line','a6','d0','d5','d7','counter','video','hp','pair0','pair1','vx0','vx1','gate')
for hooked,path in ((False,R/'tools/vendor/genesis_plus_gx_libretro.so'),(True,Path(os.environ.get('MK_TRACE_CORE',str(R/'tools/vendor/genesis_trace_libretro.so'))))):
 os.environ['MK_REFERENCE_CORE']=str(path)
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  word=lambda a:int.from_bytes(C.string_at(mem+(a&65535),2),'little')
  def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for _ in range(120):advance([])
  for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,582),(0xcb4a,0),(0xcc48,442),(0xcc4a,0)):put(a,v)
  if hooked:
   core.retro_mk_state_pointer_offsets.restype=C.c_void_p
   count=core.retro_mk_state_pointer_count();assert count==56
   pointer_offsets.extend(struct.unpack('<'+'I'*count,C.string_at(core.retro_mk_state_pointer_offsets(),count*4)))
   core.retro_mk_trace_data.restype=C.c_void_p;core.retro_mk_trace_count.restype=C.c_uint;core.retro_mk_trace_enable(1)
  trace=[]
  for t in range(165):
   if hooked:core.retro_mk_trace_clear()
   j=(t-12)//6;pattern=[[6],[],[6],[7]];buttons=pattern[j] if 0<=j<len(pattern) and (t-12)%6<5 else []
   advance([],buttons)
   row=dict(field=t,hp=word(0xcab6),counter_8882=word(0x8882),video_clock=word(0x8892),camera=word(0xab9a))
   for pre,off in (('',0),('owner_',256)):
    sp=word(0xca94+off);row[pre+'pc']=word(sp+60)*65536+word(sp+62);row[pre+'wait']=word(sp+2);row[pre+'d5']=word(sp+22);row[pre+'d7']=word(sp+30)
    for key,a in (('x',0xcb48),('xf',0xcb4a),('y',0xcb4c),('yf',0xcb4e),('vx',0xcb40),('vxf',0xcb42),('pose',0xcaf6),('flags',0xcb54)):row[pre+key]=word(a+off)
   assert row==case['trace'][t],('Reference trace changed',hooked,t)
   trace.append(row);state=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(state,len(state));digest=hashlib.sha256(state.raw).hexdigest()
   if hooked:
    old=bytearray(zlib.decompress(baseline[t]));observed=bytearray(state.raw)
    for a in pointer_offsets:old[a:a+C.sizeof(C.c_void_p)]=observed[a:a+C.sizeof(C.c_void_p)]=bytes(C.sizeof(C.c_void_p))
    assert old==observed,('Hook changed emulated save state',t,[(i,x,y) for i,(x,y) in enumerate(zip(old,observed)) if x!=y][:12])
    states.append(hashlib.sha256(old).hexdigest())
    n=core.retro_mk_trace_count();assert n<65536
    raw=C.string_at(core.retro_mk_trace_data(),n*len(keys)*4);records=[dict(zip(keys,q)) for q in struct.iter_unpack('<'+'I'*len(keys),raw)]
    events.append(dict(field=t,records=records))
   else:baseline.append(zlib.compress(state.raw))
  if hooked:core.retro_mk_trace_enable(0)
  traces.append(trace)
 folder='native-torpedo-scheduler-'+('hooked' if hooked else 'baseline')
 capture(end=0,start=999999,output=folder,resume=R/'build/throw-pair-2-4/final.state',six_button=True,experiment=experiment)
 provenance.append(json.loads((R/'build'/folder/'capture.json').read_text()))
os.environ.pop('MK_REFERENCE_CORE',None)
report=dict(source_sha256=EXPECTED,passed=True,instrumented_core_state_identical=True,excluded_host_pointer_offsets=pointer_offsets,host_pointer_bytes=C.sizeof(C.c_void_p),fields=165,source_case=[2,582,0,0,120],state_sha256=states,provenance=provenance,trace=traces[0],events=events)
(O/'native-torpedo-scheduler-reference.json').write_text(json.dumps(report,indent=2))
print('Verified all 165 normalized native save states (only declared host pointers excluded); hook did not change emulated state')
