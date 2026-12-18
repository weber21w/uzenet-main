"""Observe the native CPU as each ordinary fighter.

Campaign matches are reached by playing; one state is kept per ladder opponent.
Each case then varies only the RNG seed, difficulty word, starting distance and
a scripted human pad. Health is refilled so that rounds do not end.
"""
import ctypes as C,json,struct,sys,time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';S=R/'build/regular-cpu'
COLS='move,pose,x,y,pending,hp,target_move,target_x,target_y,target_pose,target_hp,camera,projectile'.split(',')
OFF=(0xcbfc,0xcbf6,0xcc48,0xcc4c,0xcbb8,0xcbb6,0xcafc,0xcb48,0xcb4c,0xcaf6,0xcab6,0xab9a,0xcbb4)
MODES={'idle':lambda t:[],'block':lambda t:[3],'duck':lambda t:[5],'punch':lambda t:[1] if t%24<3 else [],'jump':lambda t:[4] if t%70<3 else []}
def memory(core):
 core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;return core.retro_get_memory_data(2)
def states():
 """Win each ladder match with real attacks, as probe_campaign_arenas.py does."""
 S.mkdir(exist_ok=True);found={}
 def experiment(core,advance,saved,device):
  mem=memory(core);r=lambda a:int.from_bytes(C.string_at(mem+a,2),'little');w=lambda a,v:C.memmove(mem+a,struct.pack('<H',v),2)
  ready=0
  for t in range(20000):
   ladder=r(0xaaba);fresh=ladder not in found
   w(0xcab6,120)
   if fresh:
    # Presses only advance the between-match screens; the round is live once the
    # CPU fighter moves. Then leave the pad alone before keeping the state.
    x=r(0xcc48);advance([1] if t%20<3 and not ready else []);ready=ready+1 if r(0xcc48)!=x and r(0xcbb6)==120 and r(0xcab6)==120 else 0
    if ready>=4:
     for _ in range(45):w(0xcab6,120);w(0xcbb6,120);advance([])
     b=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(b,len(b));(S/f'{ladder}.state').write_bytes(b.raw)
     found[ladder]=dict(fighter=r(0xcc80),difficulty=r(0xaabc),field=t);print(t,ladder,found[ladder],flush=True)
     if len({v['fighter'] for v in found.values()}&set(range(7)))==7:break
    continue
   if 0<r(0xcbb6)<=120:w(0xcbb6,1);w(0xcb48,442);w(0xcc48,458)
   advance([1] if t%20<3 else [])
 capture(end=0,start=999999,output='regular-cpu',resume=R/'build/campaign-arenas/initial.state',experiment=experiment)
 (S/'states.json').write_text(json.dumps(found,indent=1));return found
def cases(args):
 ladder,info,fields,seeds,difficulties,starts=args;out=[]
 def experiment(core,advance,saved,device):
  mem=memory(core);put=lambda a,v:C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for difficulty in difficulties:
   for mode,pad in MODES.items():
    for start in starts:
     for seed in seeds:
      s=C.create_string_buffer(saved,len(saved));assert core.retro_unserialize(s,len(s))
      put(0xaa98,seed>>16);put(0xaa9a,seed);trace=[]
      for t in range(fields):
       put(0xcbb6,120);put(0xaabc,difficulty)
       if t%60==0:put(0xcab6,120)
       if t==0:put(0xcb48,struct.unpack('<H',C.string_at(mem+0xcc48,2))[0]-start);put(0xcb4a,0)
       advance(pad(t));w=struct.unpack('<32768H',C.string_at(mem,65536));trace.append([w[a//2] for a in OFF])
      out.append(dict(fighter=info['fighter'],difficulty=difficulty,mode=mode,start=start,seed=seed,trace=trace))
 capture(end=0,start=999999,output=f'regular-cpu-{ladder}',resume=S/f'{ladder}.state',experiment=experiment);return out
if __name__=='__main__':
 found=json.loads((S/'states.json').read_text()) if (S/'states.json').exists() else states()
 if 'states' in sys.argv:sys.exit()
 picked={v['fighter']:(k,v) for k,v in sorted(found.items(),key=lambda a:-int(a[0])) if v['fighter']<7};t=time.time()
 jobs=[(k,v,900,[0x12345678,0xdeadbeef,0x0badf00d],(0,2,5),(60,200)) for k,v in picked.values()]
 with ProcessPoolExecutor(3) as pool:result=sum(pool.map(cases,jobs),[])
 (O/'native-regular-cpu.json').write_text(json.dumps(dict(source_sha256=EXPECTED,columns=COLS,cases=result)));print(len(result),'cases',time.time()-t)
