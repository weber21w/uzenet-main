#!/usr/bin/env python3
"""Run production950 arithmetic, progressive pixels, input and restore clocks."""
import ctypes as C,gzip,hashlib,json
from raft_loss_host import ROOT,loss_library,party,Work
from verify_party_raft import Loss
from verify_raft_work import State
from raft_loss_features import features
from raft_dialog_render_host import dialog_renderer,Trace
from verify_raft_progress import Time,Step
from party_wire import Party,Raft
class Resume(C.Structure):_fields_=[(n,C.c_uint32)for n in ('restore','compact','tail')]
def main():
 path=ROOT/'tests/fixtures/raft_missed_original.json.gz';f=json.loads(gzip.decompress(path.read_bytes()));cal=json.loads((ROOT/'data/generated/raft/missed_calibration.json').read_text());assert cal['fixture_sha256']==hashlib.sha256(path.read_bytes()).hexdigest();maximum=readymax=stagemax=restoremax=0;stages=quiet=0;original={}
 with loss_library(('raft_loss_time.c',))as rules,dialog_renderer(('raft_progress_time.c','raft_resume.c'))as gui:
  rules.OregonRaftLossEstimate.argtypes=[C.POINTER(State),C.POINTER(Party),C.c_uint8,C.c_uint8,C.POINTER(Loss),C.POINTER(Work)];rules.OregonRaftLossEstimate.restype=C.c_uint32
  gui.OregonRaftDialogEstimate.argtypes=[C.c_uint8,C.POINTER(Party),C.c_uint8,C.POINTER(Loss)];gui.OregonRaftDialogEstimate.restype=C.c_uint32
  gui.OregonRaftProgressReset.argtypes=[C.POINTER(Time),C.c_uint8,C.c_uint8];gui.OregonRaftProgressEstimate.argtypes=[C.POINTER(Time),C.POINTER(Step)];gui.OregonRaftProgressEstimate.restype=C.c_uint32
  gui.OregonRaftResumeEstimate.argtypes=[C.c_uint8,C.POINTER(Party),C.POINTER(Raft),C.c_uint8,C.POINTER(Resume)]
  ts=(Trace*64).in_dll(gui,'dialog_trace')
  for i,e in enumerate(f['cases']):
   p=party(e);loss=Loss();work=Work();b=e['before'];s=b['scalars'];a=b['arrays'];state=State((32 if 'A$'in s else 0)|(128 if 'H1'in a else 0)|(256 if 'T$'in a else 0),e['variables']);rules.OregonRaftApplyLossWork(C.byref(p),2,C.byref(loss),C.byref(work))
   assert list(p.items)==e['after']['arrays']['I']['values'][2:9] and bytes(p.random_state).hex()==e['after']['random_state'],(i,'inventory/RNG');assert work.random_calls==e['random_calls'];assert not loss.drowned and not loss.destroyed and loss.items[0]==0
   z=sum(n>0 for n in loss.items);v=state.variables+(0 if state.flags&32 else 3);assert v==e['after_variables'],(i,'dictionary count',v,e['after_variables'])
   roll=rules.OregonRaftLossEstimate(C.byref(state),C.byref(p),p.alive.bit_count(),2,C.byref(loss),C.byref(work));d=features(e,work);assert roll==sum(d[n]*w for n,w in zip(cal['features'],cal['weights']))
   err=abs(roll+(10835 if z else 0)-e['roll_cycles'])/17030;maximum=max(maximum,err);quiet+=not z
   if not z:assert not e.get('events');continue
   if 'events'not in e:continue
   gui.TestDialogTrace((C.c_uint8*7680).from_buffer_copy(bytes.fromhex(e['before_hgr'])),C.byref(p),2,C.byref(loss));n=C.c_uint16.in_dll(gui,'dialog_trace_count').value;assert n==len(e['events']),(i,n,len(e['events']));t=Time();gui.OregonRaftProgressReset(C.byref(t),v,z)
   total=gui.OregonRaftDialogEstimate(v,C.byref(p),2,C.byref(loss));ready=abs(roll+total-e['phase_cycles'][-1])/17030;readymax=max(readymax,ready)
   for trace,event in zip(ts[:n],e['events']):
    assert bytes(trace.hgr).hex()==event['hgr'],(i,'pixels',trace.kind,trace.index)
    step=Step(trace.text,*[getattr(trace,k)for k in ('kind','index','logical','consumed','total','y','records')]);estimate=total-14 if trace.kind==5 else gui.OregonRaftProgressEstimate(C.byref(t),C.byref(step));stagemax=max(stagemax,abs(roll+estimate-event['end'])/17030);stages+=1
   r=Raft();r.position=int(s['HP']);resume=Resume();gui.OregonRaftResumeEstimate(v,C.byref(p),C.byref(r),z,C.byref(resume));restore=resume.restore;re=abs(restore-e['restore_cycles'])/17030;restoremax=max(restoremax,re)
   if e['original']:original=dict(roll_error_fields=err,ready_error_fields=ready,restore_error_fields=re,stages=n,source_ready_cycles=e['phase_cycles'][-1],native_ready_cycles=roll+total,source_restore_cycles=e['restore_cycles'],native_restore_cycles=restore)
 report=dict(status='PASS',fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),source_boundary_cases=len(f['cases'])-1,unmodified_original_paths=1,quiet_cases=quiet,exact_intermediate_framebuffers=stages,full_inventory_and_rng_match=True,max_roll_error_fields=maximum,max_input_ready_error_fields=readymax,max_stage_estimator_error_fields=stagemax,max_restore_error_fields=restoremax,original=original,scope='Production C versus independent original950 executions. Every visible operation endpoint is checked on65 cases; phases are calibrated clocks, not scanline/heap-GC equivalence.')
 print(json.dumps(report,indent=2));assert maximum<.5 and readymax<.6 and stagemax<.6 and restoremax<.2
 (ROOT/'tests/results/raft_missed_native.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
