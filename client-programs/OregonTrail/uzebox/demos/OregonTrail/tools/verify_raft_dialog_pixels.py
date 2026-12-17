#!/usr/bin/env python3
"""Compare actual dialog/UI C to self-contained original framebuffer pairs."""
import ctypes as C,gzip,hashlib,json,re
from raft_dialog_render_host import ROOT,dialog_renderer,party_loss
def main():
 path=ROOT/'tests/fixtures/raft_dialog_pixels.json.gz';f=json.loads(gzip.decompress(path.read_bytes()));out=(C.c_uint8*7680)()
 # The renderer derives stored top/height from padded cache glyphs. Check
 # that equivalence against all96 original disk descriptors, including the
 # blank space and two eight-pixel glyphs, rather than assuming it from names.
 font=json.loads((ROOT/'data/generated/font/manifest.json').read_text())
 offset=int(re.search(r'#define OTBLOB_MECC_FONT_ROWS_OFFSET (\d+)u',(ROOT/'data/generated/runtime/runtime_blob.inc').read_text())[1])
 blob=(ROOT/'data/generated/runtime/UZEBLOB.BIN').read_bytes()
 for i,d in enumerate(font['descriptors']):
  rows=blob[offset+8*i:offset+8*i+8];ink=[n for n,b in enumerate(rows) if b];top=ink[0] if ink else 8;height=ink[-1]-top+1 if ink else 0
  assert (top,height)==(d['top'],d['height']),(d['ch'],'stored font bounds')
 with dialog_renderer() as lib:
  for i,e in enumerate(f['cases']):
   p,loss,kind=party_loss(e['before']);before=bytes.fromhex(e['before_hgr']);expected=bytes.fromhex(e['after_hgr'])
   lib.TestDialog((C.c_uint8*7680).from_buffer_copy(before),C.byref(p),kind,C.byref(loss),out)
   diff=[j for j,(a,b) in enumerate(zip(out,expected)) if a!=b]
   if diff:
    (ROOT/'tests/results/dialog_actual.hgr').write_bytes(bytes(out));(ROOT/'tests/results/dialog_expected.hgr').write_bytes(expected)
   assert not diff,(i,e.get('tick'),len(diff),[(j%40,j//40,out[j],expected[j]) for j in diff[:8]])
 report=dict(status='PASS',source_fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),original_paths=f['original_count'],synthetic_boundary_cases=len(f['cases'])-f['original_count'],compared_hgr_bytes=len(f['cases'])*7680,original_font_bounds_checked=len(font['descriptors']),scope='Actual production dialog and proportional UI C, whole framebuffer including unchanged surrounding scene and artifact phase bits, compared with original instruction output. Original boundaries independently matched to unmodified Virtu captures; synthetic cases are labeled source750 text boundaries. Progressive presentation and arbitrary heap GC remain unverified.')
 (ROOT/'tests/results/raft_dialog_pixels.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
