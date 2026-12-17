#!/usr/bin/env python3
"""Check native model features, metadata and source-clock residuals independently."""
import ctypes as C,gzip,hashlib,json,subprocess,tempfile
from pathlib import Path
from raft_graphics_work_host import raft_from_variables
from raft_work_features import FEATURES,PHASES,features
from party_wire import Party,Raft
ROOT=Path(__file__).resolve().parents[1]
class State(C.Structure):
 _pack_=1
 _fields_=[('flags',C.c_uint16),('variables',C.c_uint8)]
class Time(C.Structure):_fields_=[(n,C.c_uint32) for n in ('input','steering','checks','tail')]
def meta(e):
 b=e['before']['scalars'];a=e['before']['arrays'];flags=sum(value for name,value in [('N',1),('KE',2),('X3',4),('SX',8),('TX',16),('A$',32),('S1',64)] if name in b)
 flags|=128 if 'H1' in a else 0;flags|=256 if 'T$' in a else 0
 return State(flags,e.get('before_count',len(bytes.fromhex(e.get('scalar_table_bytes','')))//7))
def main():
 fixture=ROOT/'tests/fixtures/raft_work_original.json.gz';f=json.loads(gzip.decompress(fixture.read_bytes()));cal=json.loads((ROOT/'data/generated/raft/work_calibration.json').read_text());assert cal['source_fixture_sha256']==hashlib.sha256(fixture.read_bytes()).hexdigest()
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'work.so';subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC','-DOREGON_RAFT_WORK_TEST',*[str(ROOT/n) for n in ('raft_work.c','raft_game.c','oregon_float.c','oregon_random.c')],'-o',str(so)],check=True);lib=C.CDLL(str(so));sp=C.POINTER(State);rp=C.POINTER(Raft)
  lib.OregonRaftWorkFeatures.argtypes=[sp,rp,rp,C.c_int8,C.POINTER(C.c_uint16)];lib.OregonRaftWorkComplete.argtypes=[sp,rp,rp,C.c_int8,C.POINTER(Time)];lib.OregonRaftWorkLoss.argtypes=[sp,C.c_uint8,C.c_uint8];lib.OregonRaftWorkReset.argtypes=[sp];lib.OregonRaftTick.argtypes=[rp,C.POINTER(Party),C.c_int8]
  max_errors=[0.0]*4;terminal_errors=[];count=0
  def check(e,state=None):
   nonlocal count
   state=meta(e) if state is None else state;before=raft_from_variables(e['before'],e['before_dpb']);after=raft_from_variables(e['after'],e['after_dpb']);terminal=e.get('terminal_line',1170);after.outcome={1170:0,900:1,950:2}[terminal]
   key=int(e['after']['scalars']['KE']);key=-1 if key in (136,139) else 1 if key in (138,149) else 0
   if terminal==1170:
    out=(C.c_uint16*len(FEATURES))();lib.OregonRaftWorkFeatures(C.byref(state),C.byref(before),C.byref(after),key,out);expected=features(e);assert list(out)==[expected[n] for n in FEATURES],(count,[(n,v,expected[n]) for n,v in zip(FEATURES,out) if v!=expected[n]])
   # All new RND branches must still use the production game's exact rules.
   p=Party();p.random_ready=1;p.random_state[:]=bytes.fromhex(e['before']['random_state']);actual=Raft.from_buffer_copy(bytes(before));lib.OregonRaftTick(C.byref(actual),C.byref(p),key)
   for name,_ in Raft._fields_:
    if name in ('visible','moved'):continue
    assert bytes(getattr(actual,name))==bytes(getattr(after,name)) if isinstance(getattr(actual,name),C.Array) else getattr(actual,name)==getattr(after,name),(count,name,getattr(actual,name),getattr(after,name))
   assert bytes(p.random_state).hex()==e['after']['random_state'],(count,'new source seed')
   prediction=Time();lib.OregonRaftWorkComplete(C.byref(state),C.byref(before),C.byref(after),key,C.byref(prediction))
   if terminal==1170:
    expected_parts=[sum(expected[n]*w for n,w in zip(names,weights)) for names,weights in zip(PHASES,cal['coefficients'])];assert [prediction.input,prediction.steering,prediction.checks,prediction.tail]==expected_parts
    targets=[e['line_phase_cycles']['1090'],e['line_phase_cycles']['1115'],e['line_phase_cycles']['1140'],e['cycles_to_1170']];parts=[prediction.input,prediction.steering,prediction.checks,prediction.tail+e['graphics_cycles']];accum=0
    for i,v in enumerate(parts):accum+=v;max_errors[i]=max(max_errors[i],abs(accum-targets[i])/17030)
   else:terminal_errors.append(abs(prediction.input+prediction.steering+prediction.checks-e['cycles_to_1170'])/17030)
   if 'after_count' in e:assert state.variables==e['after_count'],(count,'scalar growth',state.variables,e['after_count'])
   count+=1;return state
  for e in f['cases']:check(e)
  continuity=[]
  for scenario in f['continuous']:
   state=State();lib.OregonRaftWorkReset(C.byref(state))
   for i,e in enumerate(scenario['entries']):
    before=meta(e);assert bytes(state)==bytes(before),(scenario['capture'],i,'metadata',bytes(state),bytes(before));check(e,state)
    if e['after']['scalars']['CO']:
     next_entry=scenario['entries'][i+1] if i+1<len(scenario['entries']) else e
     lib.OregonRaftWorkLoss(C.byref(state),int('T$' in next_entry['before']['arrays']),1)
   continuity.append(dict(capture=scenario['capture'],bodies=len(scenario['entries']),later_metadata_injections=0))
 report=dict(status='PASS',source_cases=count,continuous=continuity,max_phase_errors_fields=max_errors,max_terminal_error_fields=max(terminal_errors,default=0),source_fixture_sha256=hashlib.sha256(fixture.read_bytes()).hexdigest(),scope='Actual C work features/predictions/append-only variable growth and production raft rules on new original-code RNG/input cases. BASIC timing is calibrated, not exact; graphics work is checked independently.')
 (ROOT/'tests/results/raft_work_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));assert max(max_errors)<.5 and max(terminal_errors,default=0)<.5
if __name__=='__main__':main()
