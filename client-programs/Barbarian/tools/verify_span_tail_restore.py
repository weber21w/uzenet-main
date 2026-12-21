"""Verify rejection/restoration and explain the matched painter/raster costs."""
from pathlib import Path
import hashlib,json,shutil
R=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
c=json.loads((R/'build/asm-tail-summary.json').read_text())
assert c['passed'] and not c['adopted'] and not c['published']
snapshot=R/'build/asm-tail-artifacts';before=R/'build/asm-tail-before'
assert sha(snapshot/'BARBARIA.uze')==c['rom_sha256']
for f,h in c['source_sha256'].items():assert sha(snapshot/Path(f).name)==h,f
active=sha(R/'default/BARBARIA.uze')
assert active==c['restore_target_sha256']==c['baseline_sha256']==sha(before/'BARBARIA.uze')
for name,target in (('compositor.s','platform/compositor.s'),('build_sfa.py','tools/build_sfa.py')):
    assert (before/name).read_bytes()==(R/target).read_bytes(),target
restored_test=json.loads((R/'build/asm-compositor-check.json').read_text())
assert restored_test['passed'] and restored_test['rom_sha256']==active and restored_test['cases']==4800
assert restored_test['span_kernel_cycles']['before_cycles']==restored_test['span_kernel_cycles']['after_cycles']
shutil.copyfile(R/'build/asm-compositor-check.json',R/'build/asm-tail-evidence/restored-compositor.json')
proofs={k:json.loads((R/v).read_text()) for k,v in c['proofs'].items()}
for key,p in proofs.items():
    assert p['rom_sha256']==(active if key=='before' else c['rom_sha256']),key
    if 'passed' in p:assert p['passed'],key
analysis={}
for name,key in (('restored','before'),('candidate','after')):
    t=next(t for t in proofs[key]['tests'] if t['mode']=='poses')
    functions={f['name']:f['cycles'] for f in t['functions']}
    analysis[name]=dict(rom_sha256=proofs[key]['rom_sha256'],calls=len(t['evaluations']),
        total_cycles=sum(t['render_cycles']),scanout_entries=t['function_entry_hits']['walk_video'],
        named_scanout_cycles=sum(v for n,v in functions.items() if n.startswith('walk_')),
        painter_cycles={n:functions.get(n,0) for n in ('ComposeSpan','BarbBlendPairsRaw','BarbBladeRow','BarbBladeFighterRow')},
        average_render_ms=t['average_composed_ms'])
assert analysis['restored']['calls']==analysis['candidate']['calls']==48
delta=sum(analysis['restored']['painter_cycles'].values())-sum(analysis['candidate']['painter_cycles'].values())
analysis['painter_saving_ms_per_call']=delta/28636.36/48
assert delta>0 and analysis['candidate']['scanout_entries']>analysis['restored']['scanout_entries']
report=dict(passed=True,active_rom_sha256=active,rejected_candidate_sha256=c['rom_sha256'],
    candidate_adopted=False,published=False,flash=61416,static_sram=3601,
    exact_previously_validated_rom_restored=True,restored_compositor_cases=4800,
    restored_compositor_proof='build/asm-tail-evidence/restored-compositor.json',candidate_proofs=len(proofs),analysis=analysis,
    source_sha256={f:sha(R/f) for f in ('tools/verify_span_tail_restore.py','docs/assembly-span-tails.md','README.md')})
for path in ('build/asm-tail-restoration.json','build/asm-tail-evidence/restoration.json'):
    (R/path).write_text(json.dumps(report,indent=2)+'\n')
shutil.copyfile(R/'tools/verify_span_tail_restore.py',snapshot/'verify_span_tail_restore.py')
print(json.dumps(report,indent=2))
