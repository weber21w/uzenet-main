"""Collect matching-ROM proof for the bounded blood command window."""
from pathlib import Path
import hashlib,json,re

R=Path(__file__).resolve().parents[1]
def read(path):return json.loads((R/path).read_text())
rom=(R/'default/BARBARIA.uze').read_bytes()
sha=hashlib.sha256(rom).hexdigest()
paths=dict(native='build/blood-batch-native/results.json',
 audio='build/blood-batch-audio/results.json',blood='build/blood-check.json',
 mixer='build/audio-check/three-mixer-checks.json',
 before='build/blood-batch-before-measured/results.json',
 after='build/blood-batch-after-measured/results.json')
proof={name:read(path) for name,path in paths.items()}
for name in ('native','audio','mixer'):
 assert proof[name]['passed'] and proof[name]['rom_sha256']==sha,name
n=proof['native'];audio=proof['audio'];blood=proof['blood']
assert len(n['avr_gameplay_cases'])==113 and n['menus']['passed'] and n['scrolling']['passed']
assert n['life_bars']['passed'] and n['stack_watermark']['untouched_margin']>=128
assert not n['combat_performance']['deadline_misses']
assert not n['sid_music']['final_underruns'] and not any(n['avr_audio']['sfx_underruns'])
assert audio['gameplay_effects']['all_24'] and audio['gameplay_effects']['both_lanes']
assert not audio['sid_music']['final_underruns']
assert blood['passed'] and blood['batch_cases']==594 and blood['pixel_cases']==5120
assert blood['effect_cases']==2544 and blood['head_pool_cases']==22
assert blood['command_reads_before']==5280 and blood['command_reads_after']==2418
assert proof['mixer']['cases']==864 and proof['mixer']['hsync_body_cycles']==240
baseline=(R/'build/blood-batch-before/BARBARIA.uze').read_bytes()
assert baseline[61952:]==rom[61952:],'Packed assets changed'
assert hashlib.sha256(baseline).hexdigest()==proof['before']['rom_sha256']
assert proof['after']['rom_sha256']==sha
rooms=[p for p in sorted((R/'build/network-room').glob('*/results.json'))
 if (v:=json.loads(p.read_text())).get('passed') and v.get('rom_sha256')==sha]
assert rooms
paths['network']=rooms[-1].relative_to(R).as_posix();net=read(paths['network'])
assert net['matched_settled_checks']==5 and not any(net['music_underruns'])
old={t['mode']:t for t in proof['before']['tests']};timings={}
for t in proof['after']['tests']:
 b=old[t['mode']]
 for sample in (b,t):
  assert sample['endpoint']=='render-return' and len(sample['evaluations'])==48
  assert sample['composed_frames']+sample['cached_swap_frames']+sample['retained_frames']==48
  assert sample['composed_frames']==sum(v['compose_span_calls']>0 for v in sample['evaluations'])
 assert t['composed_frames']==b['composed_frames']==(48 if t['mode']=='wound' else 26)
 timings[t['mode']]=dict(before_ms=b['average_composed_ms'],after_ms=t['average_composed_ms'],
  before_maximum_ms=b['max_composed_ms'],after_maximum_ms=t['max_composed_ms'],
  composed_calls=t['composed_frames'],cached_swaps=t['cached_swap_frames'],
  front_retains=t['retained_frames'])
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',
 (R/'build/blood-batch-build.log').read_text())
assert (int(budget[1]),int(budget[2]))==(61050,3612)
sources=('platform/blood.inc','tests/check_blood.py','docs/rendering-blood-batches.md')
report=dict(published=False,target_50hz_achieved=False,hardware_tested=False,
 rom_sha256=sha,baseline_sha256=proof['before']['rom_sha256'],
 flash_bytes=int(budget[1]),static_sram_bytes=int(budget[2]),
 stack_watermark=n['stack_watermark'],spi=read('data/platform-layout.json'),
 assets_unchanged=True,changes=['Read up to four blood rectangles per guarded SPI transfer'],
 sword_mask_command_reads=dict(before=6,after=3),
 all_masks_command_reads=dict(before=5280,after=2418,cases=594),
 timings_composed_render_return=timings,
 measurement_note='48 calls after two warmups; actual ComposeSpan hits classify composition. Wound improvement is small; no-blood moving/camera differences can reflect code layout and raster phase. No fused-row blood or independent blood histories implemented.',
 validation=paths,native_gameplay_cases=113,
 source_sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in sources})
for name in ('build/blood-batch-render-summary.json','build/render50-summary.json'):
 (R/name).write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_bytes','static_sram_bytes',
 'stack_watermark','timings_composed_render_return')},indent=2))
