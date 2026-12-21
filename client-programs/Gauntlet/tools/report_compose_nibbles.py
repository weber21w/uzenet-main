"""Summarize the short rendering optimization checks without rerunning them."""
from pathlib import Path
import hashlib,json,shutil
from uze_assets import verify
root=Path(__file__).resolve().parents[1];out=root/'build/compose-nibbles'
def read(path):return json.loads(path.read_text())
old=root/'build/monster-animation/render-handoff-final'
new=root/'build/monster-animation/compose-nibbles-final'
a,b=(read(p/'state-trace.json') for p in [old,new])
assert a==b,'Gameplay fields or SPI snapshots changed'
before,after=(read(p/'profile.json') for p in [old,new])
pixels=read(root/'build/sprite-equivalence.json')
assert pixels['passed']
assert pixels['binary_sha256']==after['binary_sha256']
gain=[a-b for a,b in zip(pixels['before_cycles'],pixels['after_cycles'])]
for source,name in [(root/'build/sprite-equivalence.json','pixels.json'),
                    (root/'build/pair-lookup/test.json','rows.json'),
                    (root/'build/pair-lookup/test.log','rows-test.log'),
                    (root/'build/decimal-share/test.json','decimal.json'),
                    (root/'build/decimal-share/test.log','decimal-test.log')]:
 shutil.copy2(source,out/name)
image=(root/'default/GAUNT128.UZE').read_bytes()
sha=hashlib.sha256(image).hexdigest();assert sha==after['binary_sha256']
assets=verify(image,root/'default')
def compact(p):return {k:p[k] for k in ['average_cycles','max_cycles','missed_frames','partial_frames','black_frames']}
r=dict(passed=True,gameplay_updates=len(b['states']),gameplay_fields=len(b['fields']),
       full_spi_snapshots=sum('world_sha256' in s for s in b['states']),
       before=compact(before),after=compact(after),
       sprite_fixture=dict(cases=len(gain),min_elapsed_saved=min(gain),
                           max_elapsed_saved=max(gain),average_elapsed_saved=sum(gain)/len(gain),
                           stack_guard_before=pixels['before_stack_guard'],stack_guard_after=pixels['after_stack_guard']),
       assets=assets,sha256=sha)
(out/'summary.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
