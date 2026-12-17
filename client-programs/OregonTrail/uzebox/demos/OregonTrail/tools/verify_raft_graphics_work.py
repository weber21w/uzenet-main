#!/usr/bin/env python3
"""Compare native numeric graphics calls with separately executed original work."""
import argparse,ctypes as C,gzip,hashlib,json
from pathlib import Path
from raft_graphics_work_host import graphics_clock,source_body_calls,ROOT

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--reuse-audio-scratch',action='store_true');args=ap.parse_args()
 f=json.loads(gzip.decompress((ROOT/'tests/fixtures/raft_work_original.json.gz').read_bytes()));errors=[];dpb_errors=[];bad=[];counts=0
 with graphics_clock() as lib:
  if args.reuse_audio_scratch:
   lib.OregonRaftGraphicsClockAudioBuffer.restype=C.POINTER(C.c_uint8)
   buffer=lib.OregonRaftGraphicsClockAudioBuffer();put=lib.OregonRaftGraphicsClockPut;draw=lib.OregonRaftGraphicsClockImage
   def reused(call,*values):
    C.memset(buffer,0xa5,384);lib.OregonRaftGraphicsClockScratchReset();return call(*values)
   lib.OregonRaftGraphicsClockPut=lambda *values:reused(put,*values)
   lib.OregonRaftGraphicsClockImage=lambda *values:reused(draw,*values)
  error=C.c_uint8.in_dll(lib,'oregon_raft_graphics_clock_error')
  for i,e in enumerate(f['cases']):
   lib.OregonRaftGraphicsClockReset();lib.OregonRaftGraphicsClockLoadDpb((C.c_uint8*48).from_buffer_copy(bytes.fromhex(e['before_dpb'])))
   cycles=source_body_calls(lib,e);dpb=(C.c_uint8*48)();lib.OregonRaftGraphicsClockDpb(dpb)
   if error.value:bad.append((i,error.value,hex(C.c_uint16.in_dll(lib,'oregon_raft_graphics_clock_address').value)))
   if cycles!=e['graphics_cycles']:errors.append(dict(case=i,tick=e['checkpoint_tick'],capture=e['capture'],native=cycles,original=e['graphics_cycles'],difference=cycles-e['graphics_cycles']))
   if bytes(dpb).hex()!=e['after_dpb']:dpb_errors.append(dict(case=i,actual=bytes(dpb).hex(),expected=e['after_dpb']))
   counts+=1
  continuous=[]
  for scenario in f.get('continuous',[]):
   lib.OregonRaftGraphicsClockReset();mismatches=0
   for e in scenario['entries']:
    dpb=(C.c_uint8*48)();lib.OregonRaftGraphicsClockDpb(dpb)
    assert bytes(dpb).hex()==e['before_dpb'],(scenario['capture'],e['tick'],'continuous DPB before')
    cycles=source_body_calls(lib,e);lib.OregonRaftGraphicsClockDpb(dpb)
    assert bytes(dpb).hex()==e['after_dpb'] and cycles==e['graphics_cycles'],(scenario['capture'],e['tick'],cycles,e['graphics_cycles'])
    assert not error.value,(scenario['capture'],e['tick'],'native access')
    state=e['after']['scalars']
    if state['CO'] and state['RO']!=-1:lib.OregonRaftGraphicsClockPut(int(state['RO'])+1,275,0)
   continuous.append(dict(capture=scenario['capture'],ticks=len(scenario['entries']),later_state_injections=0,cycles_and_all_dpb_bytes_match=True))
 report=dict(status='FAIL' if errors or dpb_errors or bad else 'PASS',source_fixture_sha256=hashlib.sha256((ROOT/'tests/fixtures/raft_work_original.json.gz').read_bytes()).hexdigest(),source_cases=counts,continuous=continuous,cycle_mismatches=len(errors),dpb_mismatches=len(dpb_errors),unmapped_accesses=len(bad),first_cycle_mismatches=errors[:8],first_dpb_mismatches=dpb_errors[:3],first_unmapped_accesses=bad[:8],scope='Actual native compiled DALLES numeric calls versus original source-clock spans; complete48-byte DPB state. Does not include BASIC interpreter overhead or certify whole runtime cadence.')
 report['audio_scratch_overwritten_between_every_call']=args.reuse_audio_scratch
 (ROOT/('tests/results/raft_graphics_workspace.json' if args.reuse_audio_scratch else 'tests/results/raft_graphics_work.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));assert report['status']=='PASS'
if __name__=='__main__':main()
