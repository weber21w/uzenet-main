#!/usr/bin/env python3
"""Compare actual C raft composition with visible original HGR tick frames."""
import argparse,ctypes as C,gzip,hashlib,json,zipfile
from pathlib import Path
from analyze_reference_tas import variables
from party_wire import Raft
from raft_render_host import raft_renderer
ROOT=Path(__file__).resolve().parents[1]
def verify_fixture():
 source=json.loads(gzip.decompress((ROOT/'tests/fixtures/raft_render_original.json.gz').read_bytes()))
 frames=glides=0
 with raft_renderer() as lib:
  assets=(ROOT/'data/generated/raft/RAFT.BIN').read_bytes();data=(C.c_uint8*len(assets)).from_buffer_copy(assets);out=(C.c_uint8*7680)()
  for scenario in source['scenarios']:
   lib.TestAssets(data,len(assets))
   for frame in scenario['frames']:
    if 'state' in frame:
     r=Raft.from_buffer_copy(bytes.fromhex(frame['state']));lib.TestRender(C.byref(r),out);frames+=1
    else:lib.TestGlide(frame['position'],out);glides+=1
    assert hashlib.sha256(bytes(out)).hexdigest()==frame['hgr_sha256'],(scenario['capture'],frame)
    if frame.get('remove_rock') is not None:
     r.rock_active[frame['remove_rock']]=0;lib.TestRender(C.byref(r),out)
 report={'status':'PASS','original_hgr_tick_frames':frames,'original_hgr_glide_frames':glides,'compared_pixel_bytes':(frames+glides)*7680,'scope':source['scope']}
 (ROOT/'tests/results/raft_render_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--capture');args=ap.parse_args()
 if args.capture is None:return verify_fixture()
 capture=ROOT/'tests/build/tas-replay'/args.capture;manifest=json.loads((capture/'replay_manifest.json').read_text())
 assert hashlib.sha256((capture/'snapshots.zip').read_bytes()).hexdigest()==manifest['capture_files']['snapshots.zip']
 with raft_renderer() as lib:
  assets=(ROOT/'data/generated/raft/RAFT.BIN').read_bytes();lib.TestAssets((C.c_uint8*len(assets)).from_buffer_copy(assets),len(assets));out=(C.c_uint8*7680)();frames=0;bad=[];glide_frames=0
  with zipfile.ZipFile(capture/'snapshots.zip') as z:
   visible=0
   for name in z.namelist():
    if not name.startswith('raft/') or not name.endswith('_1170.bin'):continue
    raw=z.read(name);v=variables(raw);s=v['scalars'];a=v['arrays'];r=Raft();r.position=int(s['HP']);r.tick=int(s['TC']);visible|=int(r.position!=16);r.visible=visible
    for i in range(2):r.rock_x[i]=int(a['RX']['values'][i]);r.rock_y[i]=int(a['RY']['values'][i]);r.rock_active[i]=int(a['FL']['values'][i])
    # FLOAT saves the next IMAGE position, after drawing the current one.
    r.sign_active=int(a['FL']['values'][2]);r.trail_active=int(a['FL']['values'][3]);r.sign_x=int(s.get('SX',0));r.sign_y=int(s.get('SY',0));r.trail_x=int(s.get('TX',0));r.trail_y=int(s.get('TY',0))
    lib.TestRender(C.byref(r),out);actual=bytes(out)
    base=0x4000;expected=bytes(raw[base+((y&7)<<10)+(((y>>3)&7)<<7)+(y>>6)*40+x] for y in range(192) for x in range(40))
    diffs=[i for i,(a,b) in enumerate(zip(actual,expected)) if a!=b]
    if diffs:
     bad.append({'tick':r.tick,'different_bytes':len(diffs),'different_pixel_bytes':sum(bool((actual[i]^expected[i])&127) for i in diffs),'first_byte':diffs[0]})
     if len(bad)==1:
      (ROOT/'tests/results/raft_render_actual.hgr').write_bytes(actual);(ROOT/'tests/results/raft_render_expected.hgr').write_bytes(expected)
    if s['CO'] and s['RO']!=-1:
     r.rock_active[int(s['RO'])]=0;lib.TestRender(C.byref(r),out)
    frames+=1
   for name in z.namelist():
    if not name.startswith('glide/'):continue
    raw=z.read(name);position=int(variables(raw)['scalars']['A']);lib.TestGlide(position,out)
    expected=bytes(raw[0x4000+((y&7)<<10)+(((y>>3)&7)<<7)+(y>>6)*40+x] for y in range(192) for x in range(40))
    assert bytes(out)==expected,(name,'glide HGR differs');glide_frames+=1
  report={'status':'FAIL' if bad else 'PASS','capture':args.capture,'frames':frames,'glide_frames':glide_frames,'mismatching_frames':len(bad),'first_mismatches':bad[:12],'scope':'Actual C framebuffer composer with continuous saved-background history versus original HGR before FLOAT1170 collision handling and after FLOAT960 PUTP; states from original snapshots, not a port input replay'}
  (ROOT/('tests/results/raft_render_'+args.capture+'.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));assert not bad,'raft framebuffer mismatches'
if __name__=='__main__':main()
