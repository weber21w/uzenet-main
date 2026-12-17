#!/usr/bin/env python3
"""Check production resume features, compaction, clocks and all DPB bytes."""
import ctypes as C,gzip,hashlib,json,subprocess,tempfile
from pathlib import Path
from party_wire import Party,Raft
from raft_resume_features import FEATURES,PHASES,features,targets
from raft_graphics_work_host import ROOT,graphics_clock,raft_from_variables
class Time(C.Structure):_fields_=[(n,C.c_uint32) for n in ('restore','compact','tail')]
def main():
 path=ROOT/'tests/fixtures/raft_resume_original.json.gz';f=json.loads(gzip.decompress(path.read_bytes()));cal=json.loads((ROOT/'data/generated/raft/resume_calibration.json').read_text());assert cal['source_fixture_sha256']==hashlib.sha256(path.read_bytes()).hexdigest();max_errors=[0.0]*3;original_errors=[0.0]*3
 with tempfile.TemporaryDirectory() as d,graphics_clock() as graphics:
  so=Path(d)/'resume.so';subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC','-DOREGON_RAFT_RESUME_TEST',*[str(ROOT/n) for n in ('raft_resume.c','raft_game.c','oregon_float.c','oregon_random.c')],'-o',str(so)],check=True)
  lib=C.CDLL(str(so));args=[C.c_uint8,C.POINTER(Party),C.POINTER(Raft),C.c_uint8];lib.OregonRaftResumeFeatures.argtypes=args+[C.POINTER(C.c_uint16)];lib.OregonRaftResumeEstimate.argtypes=args+[C.POINTER(Time)];lib.OregonRaftFinishLoss.argtypes=[C.POINTER(Party)]
  for original,entries in ((False,f['cases']),(True,f['original'])):
   for i,e in enumerate(entries):
    b=e['before'];a=e['after'];n=int(b['scalars']['NP']);p=Party();p.alive=(1<<n)-1;p.condition[:]=[int(v) for v in b['arrays']['H1']['values'][:5]]
    for j,name in enumerate(b['arrays']['N$']['values'][:5]):p.names[j].value=name.encode()
    r=raft_from_variables(b);z=int(b['scalars']['Z']);values=(C.c_uint16*len(FEATURES))();d=features(e);lib.OregonRaftResumeFeatures(e['variables'],C.byref(p),C.byref(r),z,values)
    assert list(values)==[d[name] for name in FEATURES],(original,i,'features',list(values),d)
    time=Time();lib.OregonRaftResumeEstimate(e['variables'],C.byref(p),C.byref(r),z,C.byref(time));parts=[sum(d[name]*w for name,w in zip(names,c['weights'])) for names,c in zip(PHASES,cal['phases'])]
    assert [time.restore,time.compact,time.tail]==parts
    lib.OregonRaftFinishLoss(C.byref(p));assert p.alive.bit_count()==int(a['scalars']['NP'])
    assert [v.value.decode() for v in p.names]==a['arrays']['N$']['values'][:5],(original,i,'names')
    assert list(p.condition)==a['arrays']['H1']['values'][:5],(original,i,'H1')
    graphics.OregonRaftGraphicsClockReset();graphics.OregonRaftGraphicsClockLoadDpb((C.c_uint8*48).from_buffer_copy(bytes.fromhex(e['before_dpb'])));rock=int(b['scalars']['RO']);clocks=graphics.OregonRaftGraphicsClockPut(rock+1,275,0) if rock!=-1 else 0;dpb=(C.c_uint8*48)();graphics.OregonRaftGraphicsClockDpb(dpb)
    assert clocks==e['graphics_cycles'] and bytes(dpb).hex()==e['after_dpb'],(original,i,'graphics')
    assert not C.c_uint8.in_dll(graphics,'oregon_raft_graphics_clock_error').value
    parts[2]+=clocks;accum=0
    for phase,v in enumerate(parts):
     accum+=v;err=abs(accum-e['phase_cycles'][phase])/17030;max_errors[phase]=max(max_errors[phase],err)
     if original:original_errors[phase]=max(original_errors[phase],err)
 report=dict(status='PASS',independent_source_boundary_cases=len(f['cases']),unaltered_original_paths=len(f['original']),exact_graphics_removal_clocks_and_all_dpb_bytes=True,max_phase_errors_fields=max_errors,original_max_phase_errors_fields=original_errors,full_name_and_condition_compaction_match=True,source_fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),scope='Actual production C estimator, source name-only compaction and exact numeric graphics removal. Restore/BASIC costs calibrated; arbitrary string-heap GC and per-field input/pixel equivalence are unproven.')
 (ROOT/'tests/results/raft_resume_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));assert max(max_errors)<.4 and max(original_errors)<.15
if __name__=='__main__':main()
