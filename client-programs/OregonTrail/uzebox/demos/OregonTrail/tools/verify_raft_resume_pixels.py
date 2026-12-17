#!/usr/bin/env python3
"""Verify original loss restore/removal pixels using actual production C APIs."""
import ctypes as C,gzip,hashlib,json
from raft_render_host import ROOT,raft_renderer
from party_wire import Raft

def main():
 paths=ROOT/'tests/fixtures/raft_resume_pixels.json';source=json.loads(paths.read_text());render=json.loads(gzip.decompress((ROOT/'tests/fixtures/raft_render_original.json.gz').read_bytes()));cases=0;removed=[]
 with raft_renderer() as lib:
  assets=(ROOT/'data/generated/raft/RAFT.BIN').read_bytes();data=(C.c_uint8*len(assets)).from_buffer_copy(assets);out=(C.c_uint8*7680)()
  for scenario in render['scenarios']:
   # Old input-only captures and fresh resume captures replay identical bodies.
   stationary='stationary' in scenario['capture'];capture='raft-resume-stationary74' if stationary else 'raft-resume74';expected={v['tick']:v for v in source['original'] if v['capture']==capture}
   lib.TestAssets(data,len(assets))
   for frame in scenario['frames']:
    if 'state' not in frame:continue
    r=Raft.from_buffer_copy(bytes.fromhex(frame['state']));lib.TestRender(C.byref(r),out)
    if r.tick in expected:
     e=expected[r.tick];assert hashlib.sha256(bytes(out)).hexdigest()==e['before_hgr_sha256'],(capture,r.tick,'before')
     lib.TestSaveRestore(out);assert hashlib.sha256(bytes(out)).hexdigest()==e['restored_hgr_sha256'],(capture,r.tick,'restored')
     before=bytes(out)
    if frame.get('remove_rock') is not None:r.rock_active[frame['remove_rock']]=0;lib.TestRender(C.byref(r),out)
    if r.tick in expected:
     assert hashlib.sha256(bytes(out)).hexdigest()==e['next_hgr_sha256'],(capture,r.tick,'next1070')
     removed.append(dict(capture=capture,tick=r.tick,changed_after_restoration_bytes=sum(a!=b for a,b in zip(before,out))));cases+=1
 assert cases==len(source['original']),cases
 report=dict(status='PASS',original_resume_paths=cases,checked_hgr_bytes=cases*2*7680,source_fixture_sha256=hashlib.sha256(paths.read_bytes()).hexdigest(),rock_remains_until_removal=True,cases=removed,scope='Actual C save/restore and subsequent rock removal over continuous production renderer history; exact original HGR at restored and next1070. Per-scanline drawing is not certified.')
 (ROOT/'tests/results/raft_resume_pixels.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
