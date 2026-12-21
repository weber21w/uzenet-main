"""Collect final-ROM evidence for the assembly blade probe/register allocation."""
from pathlib import Path
import hashlib,json,re,shutil
R=Path(__file__).resolve().parents[1]
def read(path):return json.loads((R/path).read_text())
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
paths=dict(native='build/asm-blade-final-native/results.json',audio='build/asm-blade-final-audio/results.json',
 instructions='build/asm-compositor-check.json',blade='build/blade-probe-check.json',
 scaling='build/scaling-check/results.json',mixer='build/audio-check/three-mixer-checks.json',
 before='build/asm-pixels-after-measured/results.json',after='build/asm-blade-final-measured/results.json')
proof={k:read(p) for k,p in paths.items()}
for k in ('native','audio','instructions','blade','mixer'):
 assert proof[k]['passed'] and proof[k]['rom_sha256']==sha,k
n=proof['native'];a=proof['audio'];ins=proof['instructions'];blade=proof['blade']
assert len(n['avr_gameplay_cases'])==113 and n['menus']['passed'] and n['scrolling']['passed']
assert n['life_bars']['passed'] and n['stack_watermark']['untouched_margin']>=128
assert not n['combat_performance']['deadline_misses'] and not n['sid_music']['final_underruns']
assert not any(n['avr_audio']['sfx_underruns'])
assert a['gameplay_effects']['all_24'] and a['gameplay_effects']['both_lanes'] and not a['sid_music']['final_underruns']
assert ins['pair_build_cases']==2400 and ins['pair_build_max_cycles']==366
assert ins['pair_build_c_reference_max_cycles']==865
assert ins['cases']==4800 and ins['row_preparation_cases']==1800 and ins['blood_row_cases']==2400
assert blade['poses']==76 and blade['groups']==1216 and blade['exact_cursor'] and blade['exact_pixels']
assert blade['abi_preserved'] and blade['deferred_without_stack'] and blade['interrupts_unchanged']
assert blade['metrics']['all_rows']['calls']==77824 and blade['metrics']['visible_only']['calls']==13264
assert blade['metrics']['visible_only']['after_cycles']<blade['metrics']['visible_only']['before_cycles']
assert proof['scaling']['passed'] and proof['scaling']['wound_history_cases']==8640
assert proof['mixer']['cases']==864 and proof['mixer']['hsync_body_cycles']==240
baseline=(R/'build/asm-blade-before/BARBARIA.uze').read_bytes()
assert baseline[61952:]==rom[61952:],'Packed assets changed'
assert hashlib.sha256(baseline).hexdigest()==proof['before']['rom_sha256']==blade['baseline_sha256']
assert proof['after']['rom_sha256']==sha
assert 'BarbComposeSpans' not in (R/'default/Barbarian.sym').read_text(),'Rejected dispatcher retained'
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
  composed_calls=t['composed_frames'],cached_swaps=t['cached_swap_frames'],front_retains=t['retained_frames'])
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-blade-register-final-build.log').read_text())
assert (int(budget[1]),int(budget[2]))==(61394,3620)
evidence=R/'build/asm-blade-evidence';evidence.mkdir(exist_ok=True)
for k in ('instructions','blade','scaling','mixer'):
 target=evidence/f'{k}.json';shutil.copyfile(R/paths[k],target);paths[k]=target.relative_to(R).as_posix()
sources=('platform/compositor.inc','platform/compositor.s','platform/blit_pairs.s',
 'tests/check_asm_compositor.py','tests/check_blade_probe.py','tools/profile_render.py')
report=dict(published=False,target_50hz_achieved=False,hardware_tested=False,rom_sha256=sha,
 baseline_sha256=proof['before']['rom_sha256'],flash_bytes=int(budget[1]),static_sram_bytes=int(budget[2]),
 stack_watermark=n['stack_watermark'],spi=read('data/platform-layout.json'),assets_unchanged=True,
 changes=['Probe future-row blade commands before the register-save prologue',
 'Reuse the computed local row and omit forward-facing width lookups',
 'Use caller-saved state to reduce full-path saved registers from sixteen to twelve'],
 blade_kernel=blade['metrics'],timings_composed_render_return=timings,
 measurement_note='Matched 48-call traces after two warmups in the same mode order as the baseline. Actual ComposeSpan hits classify composition; cached swaps are excluded. Blade-kernel cycle gains do not establish a steady 50 Hz renderer.',
 validation=paths,native_gameplay_cases=113,
 source_sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in sources})
for path in ('build/asm-blade-render-summary.json','build/render50-summary.json'):
 (R/path).write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_bytes','static_sram_bytes','stack_watermark','timings_composed_render_return')},indent=2))
