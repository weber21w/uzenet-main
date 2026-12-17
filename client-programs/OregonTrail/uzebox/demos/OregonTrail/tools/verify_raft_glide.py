#!/usr/bin/env python3
"""Production C glide clocks, full DPB and pixels over independent960 cases."""
import ctypes as C,gzip,hashlib,json
from raft_graphics_work_host import ROOT,graphics_clock
from raft_render_host import raft_renderer
from verify_raft_work import State
from party_wire import Raft
from calibrate_raft_glide import rows,FEATURES

def main():
 path=ROOT/'tests/fixtures/raft_glide_original.json.gz';f=json.loads(gzip.decompress(path.read_bytes()));cal=json.loads((ROOT/'data/generated/raft/glide_calibration.json').read_text());assert cal['fixture_sha256']==hashlib.sha256(path.read_bytes()).hexdigest();phase_rows=list(rows(f));row_index=0;maximum=phase_max=0;count=0;original=[]
 with graphics_clock(('raft_work.c',))as lib:
  lib.OregonRaftGlideWork.argtypes=[C.POINTER(State),C.c_uint8,C.c_uint8];lib.OregonRaftGlideWork.restype=C.c_uint16;error=C.c_uint8.in_dll(lib,'oregon_raft_graphics_clock_error');dpb=(C.c_uint8*48)()
  for ci,e in enumerate(f['cases']):
   arrays=e['before']['arrays'];state=State((128 if 'H1'in arrays else 0)|(256 if 'T$'in arrays else 0),e['variables']);lib.OregonRaftGraphicsClockReset();lib.OregonRaftGraphicsClockLoadDpb((C.c_uint8*48).from_buffer_copy(bytes.fromhex(e['before_dpb'])));total=0;ends=[]
   for i,step in enumerate(e['steps']):
    position=e['start_position']+i;phase=min(i,2);work=lib.OregonRaftGlideWork(C.byref(state),position,phase);owner,features,target=phase_rows[row_index];row_index+=1;assert owner==ci and work==sum(features[n]*cal['weights'][n]for n in FEATURES);phase_max=max(phase_max,abs(work-target))
    x=84+8*position;y=5*position-6;graphics=lib.OregonRaftGraphicsClockPut(0,x,y);assert graphics==step['end']-step['start'],(ci,i,'exact graphics cycles',graphics,step['end']-step['start']);lib.OregonRaftGraphicsClockDpb(dpb);assert bytes(dpb).hex()==step['dpb'] and not error.value,(ci,i,'DPB/mapped access')
    total+=work+graphics;err=(total-step['end'])/17030;maximum=max(maximum,abs(err));ends.append(dict(position=position,source_cycles=step['end'],native_cycles=total,error_fields=err));count+=1
   tail=lib.OregonRaftGlideWork(C.byref(state),17,3 if len(e['steps'])==1 else 4);owner,features,target=phase_rows[row_index];row_index+=1;assert owner==ci and tail==sum(features[n]*cal['weights'][n]for n in FEATURES);phase_max=max(phase_max,abs(tail-target));total+=tail;maximum=max(maximum,abs(total-e['terminal_cycles'])/17030)
   assert e['after']['random_state']==e['before']['random_state'] and e['after']['arrays']['I']==arrays['I'] and e['after']['scalars']['TC']==e['before']['scalars']['TC']
   if e['original']:original=dict(stages=ends,source_terminal_cycles=e['terminal_cycles'],native_terminal_cycles=total)
 assert row_index==len(phase_rows)
 rf=json.loads(gzip.decompress((ROOT/'tests/fixtures/raft_render_original.json.gz').read_bytes()));groups={}
 for e in f['cases']:groups.setdefault((e['render_capture'],e['render_tick']),[]).append(e)
 pixels=0
 with raft_renderer()as lib:
  assets=(ROOT/'data/generated/raft/RAFT.BIN').read_bytes();out=(C.c_uint8*7680)()
  for (capture,tick),entries in groups.items():
   lib.TestAssets((C.c_uint8*len(assets)).from_buffer_copy(assets),len(assets));scenario=next(e for e in rf['scenarios']if e['capture']==capture)
   for frame in scenario['frames']:
    if 'state'not in frame:continue
    r=Raft.from_buffer_copy(bytes.fromhex(frame['state']));lib.TestRender(C.byref(r),out)
    if r.tick==tick:break
    if frame.get('remove_rock')is not None:r.rock_active[frame['remove_rock']]=0;lib.TestRender(C.byref(r),out)
   assert r.tick==tick;lib.TestCheckpointSave()
   for e in entries:
    lib.TestCheckpointLoad(out);assert hashlib.sha256(bytes(out)).hexdigest()==e['before_hgr_sha256'],(capture,tick,'before')
    for i,step in enumerate(e['steps']):
     lib.TestGlide(e['start_position']+i,out)
     if 'hgr'in step:assert bytes(out).hex()==step['hgr']
     else:assert hashlib.sha256(bytes(out)).hexdigest()==step['hgr_sha256'],(capture,tick,e['start_position'],i,'pixels')
     pixels+=1
 assert count==pixels;assert maximum<.05 and phase_max<220
 report=dict(status='PASS',fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),source_sequences=len(f['cases']),original_paths=1,labeled_boundary_sequences=len(f['cases'])-1,source_basic_phases=len(phase_rows),exact_graphics_calls=count,exact_dpb_endpoints=count,exact_hgr_frames=pixels,positions=list(range(18)),max_basic_phase_residual_cycles=phase_max,max_cumulative_residual_fields=maximum,no_inventory_rng_or_tick_changes=True,original=original,scope='Actual C numeric graphics, complete DPB and progressive frames with restored native saved-background history. BASIC delays are calibrated; complete transition/loading after900 and source scanlines remain unproven.')
 (ROOT/'tests/results/raft_glide_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
