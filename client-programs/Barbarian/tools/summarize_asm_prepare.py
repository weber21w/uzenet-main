"""Collect matching-ROM evidence for decoded-header row repair."""
from pathlib import Path
import hashlib,json,re,shutil
R=Path(__file__).resolve().parents[1]
def read(path):return json.loads((R/path).read_text(encoding='utf-8'))
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
paths=dict(native='build/asm-prepare-final-native/results.json',audio='build/asm-prepare-final-audio/results.json',
 instructions='build/asm-compositor-check.json',history='build/prepare-history-check.json',
 scaling='build/scaling-check/results.json',
 mixer='build/audio-check/three-mixer-checks.json',
 before='build/asm-edge-measured/results.json',after='build/asm-prepare-final-measured/results.json')
proof={k:read(v) for k,v in paths.items()}
for k in ('native','audio','instructions','history','mixer'):
 assert proof[k]['passed'] and proof[k]['rom_sha256']==sha,k
n=proof['native'];a=proof['audio'];ins=proof['instructions'];history=proof['history']
assert len(n['avr_gameplay_cases'])==113 and n['menus']['passed'] and n['scrolling']['passed']
assert n['life_bars']['passed'] and n['stack_watermark']['untouched_margin']>=128
assert not n['combat_performance']['deadline_misses'] and not n['sid_music']['final_underruns']
assert not any(n['avr_audio']['sfx_underruns'])
assert a['gameplay_effects']['all_24'] and a['gameplay_effects']['both_lanes'] and not a['sid_music']['final_underruns']
assert ins['cases']==4800 and ins['row_preparation_cases']==1800 and ins['row_exact_baseline_memory']
assert ins['row_kernel_cycles']['all']['after_cycles']<ins['row_kernel_cycles']['all']['before_cycles']
assert history['poses']==76 and history['groups']==304 and history['row_calls']==38912
assert history['exact_memory'] and history['abi_preserved'] and history['interrupts_unchanged']
assert history['after_cycles']<history['before_cycles']
assert history['old_maximum_saved_register_bytes']==20 and history['new_maximum_saved_register_bytes']==18
assert proof['mixer']['cases']==864 and proof['mixer']['hsync_body_cycles']==240
assert proof['scaling']['passed'] and proof['scaling']['wound_history_cases']==8640
baseline=(R/'build/asm-prepare-before/BARBARIA.uze').read_bytes()
assert baseline[61952:]==rom[61952:],'Packed assets changed'
assert hashlib.sha256(baseline).hexdigest()==proof['before']['rom_sha256']==history['baseline_sha256']==ins['baseline_sha256']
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
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-prepare-hoist-build.log').read_text())
assert (int(budget[1]),int(budget[2]))==(61384,3620)
evidence=R/'build/asm-prepare-evidence';evidence.mkdir(exist_ok=True)
for k in ('instructions','history','scaling','mixer'):
 target=evidence/f'{k}.json';shutil.copyfile(R/paths[k],target);paths[k]=target.relative_to(R).as_posix()
for source in ('platform/compositor.s','platform/compositor.inc','default/Barbarian.lss'):
 shutil.copyfile(R/source,evidence/Path(source).name)
report=dict(published=False,target_50hz_achieved=False,hardware_tested=False,rom_sha256=sha,
 baseline_sha256=history['baseline_sha256'],flash_bytes=int(budget[1]),static_sram_bytes=int(budget[2]),
 stack_watermark=n['stack_watermark'],spi=read('data/platform-layout.json'),assets_unchanged=True,
 changes=['Use decoded header readiness and emptiness to repair unchanged pose/y histories without another Y-bounds lookup',
 'Hoist pose/y comparisons into frame preparation and pass their result in existing damage bytes',
 'Read sprite widths only for mirrored nonempty current rows',
 'Commit source offsets through X without pushing and restoring Z'],
 row_kernel=ins['row_kernel_cycles'],history_kernel=history,timings_composed_render_return=timings,
 measurement_note='Matched 48-call traces with two warmups, in the same workload order as the preceding ROM. ComposeSpan entry hits identify actual composition; cached swaps are excluded. Durations include interrupts and raster/SPI waits. Improved means do not establish a steady 50 Hz renderer.',
 validation=paths,native_gameplay_cases=113,
 source_sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in
 ('platform/compositor.s','platform/compositor.inc','tests/check_prepare_history.py','tests/check_asm_compositor.py','tools/profile_render.py')})
for path in ('build/asm-prepare-render-summary.json','build/render50-summary.json'):
 (R/path).write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_bytes','static_sram_bytes','stack_watermark','timings_composed_render_return')},indent=2))
