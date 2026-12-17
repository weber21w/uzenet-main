#!/usr/bin/env python3
"""Production final sprite/DPB work and saved-background pixels at900."""
import ctypes as C,gzip,hashlib,json,re
from raft_graphics_work_host import ROOT,graphics_clock
from raft_render_host import raft_renderer
from party_wire import Raft

def main():
 path=ROOT/'tests/fixtures/raft_landing_original.json.gz';f=json.loads(gzip.decompress(path.read_bytes()));clock=(ROOT/'raft_clock.h').read_text();pre=int(re.search(r'#define OREGON_RAFT_LANDING_PRELUDE (\d+)u',clock)[1]);tail=int(re.search(r'#define OREGON_RAFT_LANDING_TAIL (\d+)u',clock)[1]);dpb=(C.c_uint8*48)()
 with graphics_clock()as lib:
  for e in f['cases']:
   lib.OregonRaftGraphicsClockReset();lib.OregonRaftGraphicsClockLoadDpb((C.c_uint8*48).from_buffer_copy(bytes.fromhex(e['before_dpb'])));cycles=lib.OregonRaftGraphicsClockPut(0,220,79);lib.OregonRaftGraphicsClockDpb(dpb)
   assert cycles==e['graphics_cycles']and bytes(dpb).hex()==e['after_dpb'];assert not C.c_uint8.in_dll(lib,'oregon_raft_graphics_clock_error').value
   assert pre==e['draw_start']and pre+cycles==e['draw_end']and pre+cycles+tail==e['disk_gate']
 rf=json.loads(gzip.decompress((ROOT/'tests/fixtures/raft_render_original.json.gz').read_bytes()));changed=[]
 with raft_renderer()as lib:
  assets=(ROOT/'data/generated/raft/RAFT.BIN').read_bytes();out=(C.c_uint8*7680)()
  for e in f['cases']:
   lib.TestAssets((C.c_uint8*len(assets)).from_buffer_copy(assets),len(assets));scenario=next(s for s in rf['scenarios']if s['capture']==e['render_capture'])
   for frame in scenario['frames']:
    if 'state'not in frame:continue
    r=Raft.from_buffer_copy(bytes.fromhex(frame['state']));lib.TestRender(C.byref(r),out)
    if r.tick==e['render_tick']:break
    if frame.get('remove_rock')is not None:r.rock_active[frame['remove_rock']]=0;lib.TestRender(C.byref(r),out)
   assert r.tick==e['render_tick']
   for p in e.get('glide_prefix',[]):lib.TestGlide(p,out)
   assert bytes(out).hex()==e['before_hgr'];before=bytes(out);lib.TestGlide(17,out);assert bytes(out).hex()==e['after_hgr'],(e['capture'],e['tick'],'final picture');changed.append(dict(capture=e['capture'],tick=e['tick'],changed_bytes=sum(a!=b for a,b in zip(before,out))))
 report=dict(status='PASS',fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),source_cases=len(f['cases']),independent_original_paths=sum(e['original']for e in f['cases']),exact_graphics_calls=len(f['cases']),exact_dpb_endpoints=len(f['cases']),exact_hgr_frames=len(f['cases']),prelude_cycles=pre,post_draw_cycles=tail,source_phase_cycles_exact_on_fixture=True,changed=changed,scope='Actual C900 PUTP counter, full DPB and pixels against original instruction/capture evidence. Scalar setup/tail are measured constants on these paths;33000 disk check/reads and WIN startup are excluded.')
 (ROOT/'tests/results/raft_landing_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
