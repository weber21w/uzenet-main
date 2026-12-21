"""Collect matching-ROM evidence for packed edge-pixel extraction."""
from pathlib import Path
import hashlib,json,re,shutil
R=Path(__file__).resolve().parents[1]
def read(path):return json.loads((R/path).read_text(encoding='utf-8'))
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
paths=dict(native='build/asm-edge-native/results.json',audio='build/asm-edge-audio/results.json',
 instructions='build/asm-compositor-check.json',edge='build/edge-pixels-check.json',
 pairs='build/blit-pairs-check.json',mixer='build/audio-check/three-mixer-checks.json',
 before='build/asm-blade-final-measured/results.json',after='build/asm-edge-measured/results.json')
proof={k:read(v) for k,v in paths.items()}
for k in ('native','audio','instructions','edge','pairs','mixer'):
 assert proof[k]['passed'] and proof[k]['rom_sha256']==sha,k
n=proof['native'];a=proof['audio'];edge=proof['edge']
assert len(n['avr_gameplay_cases'])==113 and n['menus']['passed'] and n['scrolling']['passed']
assert n['life_bars']['passed'] and n['stack_watermark']['untouched_margin']>=128
assert not n['combat_performance']['deadline_misses'] and not n['sid_music']['final_underruns']
assert not any(n['avr_audio']['sfx_underruns'])
assert a['gameplay_effects']['all_24'] and a['gameplay_effects']['both_lanes'] and not a['sid_music']['final_underruns']
assert edge['cases']==4096 and edge['exact_pixels'] and edge['exact_memory_writes'] and edge['abi_preserved']
assert edge['interrupts_unchanged'] and edge['all_source_bytes'] and edge['both_facings'] and edge['both_destination_nibbles']
assert proof['instructions']['cases']==4800 and proof['pairs']['cases']==2000 and proof['mixer']['cases']==864
baseline=(R/'build/asm-edge-before/BARBARIA.uze').read_bytes()
assert baseline[61952:]==rom[61952:],'Packed assets changed'
assert hashlib.sha256(baseline).hexdigest()==proof['before']['rom_sha256']==edge['baseline_sha256']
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
  assert sample['composed_frames']==sum(v['compose_span_calls']>0 for v in sample['evaluations'])
 assert t['composed_frames']==b['composed_frames']==(48 if t['mode'] in ('wound','poses') else 26)
 timings[t['mode']]=dict(before_ms=b['average_composed_ms'],after_ms=t['average_composed_ms'],
  before_maximum_ms=b['max_composed_ms'],after_maximum_ms=t['max_composed_ms'],
  composed_calls=t['composed_frames'],cached_swaps=t['cached_swap_frames'])
assert set(timings)=={'moving','wound','camera-live','poses'}
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-edge-build.log').read_text())
assert (int(budget[1]),int(budget[2]))==(61388,3620)
evidence=R/'build/asm-edge-evidence';evidence.mkdir(exist_ok=True)
for k in ('instructions','edge','pairs','mixer'):
 target=evidence/f'{k}.json';shutil.copyfile(R/paths[k],target);paths[k]=target.relative_to(R).as_posix()
report=dict(published=False,target_50hz_achieved=False,hardware_tested=False,rom_sha256=sha,
 baseline_sha256=edge['baseline_sha256'],flash_bytes=int(budget[1]),static_sram_bytes=int(budget[2]),
 stack_watermark=n['stack_watermark'],spi=read('data/platform-layout.json'),assets_unchanged=True,
 change='Select a nibble and bit pair instead of looping over preceding packed pixels',
 edge_kernel=edge['phase_cycles'],timings_composed_render_return=timings,
 measurement_note='Matched 48-call traces with two warmups, in the same workload order as the preceding ROM. ComposeSpan entry hits identify actual composition; cached swaps are excluded. Durations include interrupts and raster/SPI waits. A faster edge kernel does not establish a steady 50 Hz renderer.',
 validation=paths,native_gameplay_cases=113,
 source_sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in
 ('platform/compositor.s','tests/check_edge_pixels.py','tests/check_asm_compositor.py','tools/profile_render.py')})
for path in ('build/asm-edge-render-summary.json','build/render50-summary.json'):
 (R/path).write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_bytes','static_sram_bytes','stack_watermark','timings_composed_render_return')},indent=2))
