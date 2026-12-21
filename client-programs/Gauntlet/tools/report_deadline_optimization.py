"""Summarize final deadline evidence without trusting stale firmware reports."""
import hashlib,json,shutil
from pathlib import Path
from uze_assets import verify
root=Path(__file__).resolve().parents[1];out=root/'build/deadline-optimization'
def read(p):return json.loads(p.read_text())
firmware=root/'default';image=(firmware/'GAUNT128.UZE').read_bytes();sha=hashlib.sha256(image).hexdigest()
bench=root/'build/monster-animation';fixtures={}
for mode in ['cardinal','diagonal']:
    before=read(bench/('deadline-before-long-'+mode)/'profile.json')
    after=read(bench/('deadline-final-'+mode)/'profile.json')
    a=read(bench/('deadline-before-long-'+mode)/'state-trace.json')
    b=read(bench/('deadline-final-'+mode)/'state-trace.json')
    assert a==b and len(a['states'])==720,mode
    assert after['binary_sha256']==sha and after['missed_frames']==after['partial_frames']==after['black_frames']==0
    keys=['updates','average_cycles','max_cycles','missed_frames','partial_frames','black_frames']
    fixtures[mode]=dict(before={k:before[k] for k in keys},after={k:after[k] for k in keys},
        fields=len(a['fields']),updates=len(a['states']),full_spi_snapshots=sum('world_sha256' in s for s in a['states']),
        states_and_spi_identical=True,average_logic_before=sum(s['logic'] for s in before['samples'])/720,
        average_logic_after=sum(s['logic'] for s in after['samples'])/720)
before=read(bench/'deadline-before-single/profile.json');after=read(bench/'deadline-final-single/profile.json')
assert after['binary_sha256']==sha and after['missed_frames']==0
assert read(bench/'deadline-before-single/state-trace.json')==read(bench/'deadline-final-single/state-trace.json')
fixtures['single_player']=dict(before={k:before[k] for k in keys},after={k:after[k] for k in keys},states_and_spi_identical=True)
checks={}
for name,path in {
 'cache':out/'cache-prefix.json','viewport':out/'viewport.json','whole_sprite':out/'rows.json',
 'collision':root/'build/collision-cull/test.json','movement':root/'build/movement-spi/test.json',
 'pair_codec':root/'build/pair-lookup/test.json','audio_hud_oracles':root/'build/hot-asm/oracle.json',
 'units':out/'units.json','tas':out/'tas-proof.json','partial_pixels':root/'build/render-handoff/pixels.json',
 'normal_pixels':out/'pixels-normal.json','hurt_pixels':out/'pixels-hurt.json',
 'audio_hardware':root/'build/hot-asm/audio-emulator.json'}.items():
    r=read(path)
    if name=='units':assert all(v['passed'] for v in r.values())
    else:assert r['passed'],name
    if 'binary_sha256' in r:assert r['binary_sha256']==sha,name
    checks[name]=r
memory=read(firmware/'memory.json');assert memory['flash']<=61440
result=dict(passed=True,binary_sha256=sha,memory=memory,before_memory=read(out/'before/memory.json'),
    assets=verify(image,firmware),fixtures=fixtures,checks=checks,
    gameplay_limits_or_rules_changed=False,fallback_and_miss_accounting_enabled=True,published=False)
publication=root/'network/publication.json'
if publication.exists():
    p=read(publication)
    if p.get('passed') and p.get('sha256')==sha:
        result['published']=True
        result['publication']={k:p[k] for k in ['id','build','version','download_url','static_url']}
(out/'summary.json').write_text(json.dumps(result,indent=2)+'\n')
for name in ['GAUNT128.UZE','Gauntlet.sym','memory.json']:shutil.copy2(firmware/name,out/('final-'+name))
print(json.dumps({k:v for k,v in result.items() if k!='checks'},indent=2))
