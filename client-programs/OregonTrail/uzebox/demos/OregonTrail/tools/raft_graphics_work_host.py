"""Host adapter for the generated native original-graphics work counter."""
import ctypes as C,subprocess,tempfile
from contextlib import contextmanager
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
@contextmanager
def graphics_clock(extra=()):
 with tempfile.TemporaryDirectory(prefix='oregon-graphics-clock-') as d:
  so=Path(d)/'clock.so';subprocess.run(['cc','-O2','-std=c99','-shared','-fPIC','-DOREGON_GRAPHICS_CLOCK_TEST',str(ROOT/'raft_graphics_work.c'),*[str(ROOT/n)for n in extra],'-o',str(so)],check=True)
  lib=C.CDLL(str(so));B=C.POINTER(C.c_uint8);lib.OregonRaftGraphicsClockPut.argtypes=[C.c_uint8,C.c_int16,C.c_int16];lib.OregonRaftGraphicsClockPut.restype=C.c_uint32
  lib.OregonRaftGraphicsClockImage.argtypes=[C.c_uint8,C.c_int16,C.c_int16];lib.OregonRaftGraphicsClockImage.restype=C.c_uint32
  lib.OregonRaftGraphicsClockDpb.argtypes=[B];lib.OregonRaftGraphicsClockLoadDpb.argtypes=[B]
  yield lib

def source_body_calls(lib,case):
 b=case['before'];a=case['after'];s=a['scalars'];old=b['arrays']['FL']['values'];new=a['arrays']['FL']['values'];cycles=0
 if case.get('terminal_line',1170)!=1170:return 0
 if s['HP']!=b['scalars']['LP']:cycles+=lib.OregonRaftGraphicsClockPut(0,int(s['X']),int(s['Y']))
 if new[2]:cycles+=lib.OregonRaftGraphicsClockImage(4,int(s['SX']-6),int(s['SY']+3))
 if new[3]:cycles+=lib.OregonRaftGraphicsClockImage(5,int(s['TX']-6),int(s['TY']+3))
 for i in range(2):
  if old[i] or new[i]:cycles+=lib.OregonRaftGraphicsClockPut(i+1,int(a['arrays']['RX']['values'][i]),int(a['arrays']['RY']['values'][i]))
 for i in (1,0):
  if (old[i] or new[i]) and not new[i]:cycles+=lib.OregonRaftGraphicsClockPut(i+1,275,0)
 return cycles


def raft_from_variables(v,dpb=None):
 from party_wire import Raft
 r=Raft();s=v['scalars'];a=v['arrays'];r.tick=int(s['TC']);r.position=int(s['HP']);r.direction=int(s['DI'])
 for i in range(2):r.rock_x[i]=int(a['RX']['values'][i]);r.rock_y[i]=int(a['RY']['values'][i]);r.rock_active[i]=int(a['FL']['values'][i])
 r.sign_active=int(a['FL']['values'][2]);r.trail_active=int(a['FL']['values'][3])
 r.sign_x=int(s.get('SX',0));r.sign_y=int(s.get('SY',0));r.trail_x=int(s.get('TX',0));r.trail_y=int(s.get('TY',0));r.collision=0 if not s['CO'] else (1 if s['RO']==-1 else 2+int(s['RO']))
 if dpb:r.visible=int(bool(bytes.fromhex(dpb)[0]&128))
 r.moved=int(s['X1']-(84+8*r.position)==6)
 return r
