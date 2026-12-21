"""Collect wound-band evidence with composition separated from cached swaps."""
from pathlib import Path
import hashlib,json,re,shutil
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text())
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
paths=dict(native='build/wound-band-native/results.json',audio='build/wound-band-audio/results.json',
 instructions='build/asm-compositor-check.json',pairs='build/blit-pairs-check.json',
 scaling='build/scaling-check/results.json',blood='build/blood-check.json',
 before='build/wound-compose-before/results.json',after='build/wound-compose-after/results.json')
e={k:read(p) for k,p in paths.items()}
for k in ('native','audio','instructions','pairs'):
 assert e[k]['passed'] and e[k]['rom_sha256']==sha,k
assert e['after']['rom_sha256']==sha
n=e['native'];a=e['audio'];ins=e['instructions']
assert len(n['avr_gameplay_cases'])==113 and n['menus']['passed'] and n['scrolling']['passed']
assert n['life_bars']['passed'] and n['stack_watermark']['untouched_margin']>=128
assert not n['combat_performance']['deadline_misses']
assert not n['sid_music']['final_underruns'] and not any(n['avr_audio']['sfx_underruns'])
assert a['gameplay_effects']['all_24'] and a['gameplay_effects']['both_lanes']
assert not a['sid_music']['final_underruns']
assert ins['cases']==4800 and ins['row_preparation_cases']==1800 and ins['row_range_cases']==2400
assert ins['wound_repair_band']==[32,60]
assert e['scaling']['passed'] and e['scaling']['wound_history_cases']==8640
assert e['scaling']['wound_band_clipped_poses'] and e['blood']['passed']
assert e['blood']['sword_repair_band']==[32,60]
baseline=(R/'build/wound-band-before/BARBARIA.uze').read_bytes()
assert baseline[61952:]==rom[61952:],'Packed assets changed'
assert hashlib.sha256(baseline).hexdigest()==e['before']['rom_sha256']
rooms=[p for p in sorted((R/'build/network-room').glob('*/results.json'))
 if (v:=json.loads(p.read_text())).get('passed') and v.get('rom_sha256')==sha]
assert rooms,'No matching-ROM room test'
paths['network']=rooms[-1].relative_to(R).as_posix();net=read(paths['network'])
assert net['matched_settled_checks']==5 and not any(net['music_underruns'])
old={t['mode']:t for t in e['before']['tests']};composed={};all_calls={}
legacy={t['mode']:t for t in read('build/row-tight-measured/results.json')['tests']}
for t in e['after']['tests']:
 b=old[t['mode']]
 assert b['render_cycles']==legacy[t['mode']]['render_cycles'],'Counter observations changed baseline cycles'
 for sample in (b,t):
  assert sample['endpoint']=='render-return'
  assert len(sample['evaluations'])==12
  assert sample['composed_frames']+sample['cached_swap_frames']+sample['retained_frames']==12
  assert sample['composed_frames']==sum(v['compose_span_calls']>0 for v in sample['evaluations'])
  assert sample['retained_frames']==0
 assert t['composed_frames']==b['composed_frames']==(12 if t['mode']=='wound' else 8)
 before=b['average_composed_ms'];after=t['average_composed_ms']
 composed[t['mode']]=dict(before_ms=before,after_ms=after,before_maximum_ms=b['max_composed_ms'],
  maximum_ms=t['max_composed_ms'],improvement_percent=100*(before-after)/before,
  composed_calls=t['composed_frames'],cached_swaps=t['cached_swap_frames'],front_retains=t['retained_frames'])
 all_calls[t['mode']]=dict(before_ms=b['average_evaluation_ms'],after_ms=t['average_evaluation_ms'])
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/wound-band-build.log').read_text())
symbols={v[-1]:int(v[0],16) for line in (R/'default/Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
assert symbols['BarbRowRange']==0x57e and symbols['audio_music_delta']==0x600
proof=R/'build/wound-evidence';proof.mkdir(exist_ok=True)
for k in ('instructions','pairs','scaling','blood'):
 target=proof/f'{k}.json';shutil.copyfile(R/paths[k],target);paths[k]=target.relative_to(R).as_posix()
sources=('platform/compositor.s','platform/compositor.inc','tools/build_blood.py','tools/profile_render.py',
 'tests/check_asm_compositor.py','tests/check_scaling.py','tests/check_blood.py')
report=dict(published=False,target_50hz_achieved=False,hardware_tested=False,rom_sha256=sha,
 baseline_sha256=e['before']['rom_sha256'],flash_bytes=int(budget[1]),static_sram_bytes=int(budget[2]),
 stack_watermark=n['stack_watermark'],spi=read('data/platform-layout.json'),assets_unchanged=True,
 changes=['Wound-owner vertical bounds union sprite bounds with body rows 32..59',
 'Twelve-pixel wound repair width restricted to the actual blood band',
 'Shared assembly bound reader for row ranges and old-row repairs',
 'Emulator ComposeSpan hits distinguish composition from cached swaps and front retains'],
 timings_composed_render_return=composed,timings_all_evaluations=all_calls,
 measurement_correction='Earlier all-evaluation averages included four cached-backbuffer swaps in twelve ordinary calls. These were presentations without span composition, not front-image retains. Composition-only means are the draw-budget measure.',
 legacy_cycles_reproduced=True,validation=paths,native_gameplay_cases=113,
 source_sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in sources})
for name in ('build/wound-render-summary.json','build/render50-summary.json'):
 (R/name).write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_bytes','static_sram_bytes','stack_watermark','timings_composed_render_return')},indent=2))
