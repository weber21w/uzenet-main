"""Collect final-ROM evidence for the assembly compressed-audio producer."""
from pathlib import Path
import hashlib,json,re,shutil
R=Path(__file__).resolve().parents[1]
def read(path):return json.loads((R/path).read_text(encoding='utf-8'))
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
paths=dict(native='build/asm-refill-native/results.json',audio='build/asm-refill-audio/results.json',
 producer='build/audio-refill-asm-check.json',compositor='build/asm-compositor-check.json',
 host_audio='build/audio-check/sfa-results.json',mixer='build/audio-check/three-mixer-checks.json',
 headroom='build/audio-check/mix-headroom.json',
 before='build/asm-prepare-final-measured/results.json',after='build/asm-refill-measured/results.json')
proof={k:read(v) for k,v in paths.items()}
for k in ('native','audio','producer','compositor','mixer','headroom'):
 assert proof[k]['passed'] and proof[k]['rom_sha256']==sha,k
n=proof['native'];a=proof['audio'];producer=proof['producer']
assert len(n['avr_gameplay_cases'])==113 and n['menus']['passed'] and n['scrolling']['passed']
assert n['life_bars']['passed'] and n['stack_watermark']['untouched_margin']>=128
assert not n['combat_performance']['deadline_misses'] and not n['sid_music']['final_underruns']
assert not any(n['avr_audio']['sfx_underruns'])
assert a['gameplay_effects']['all_24'] and a['gameplay_effects']['both_lanes'] and not a['sid_music']['final_underruns']
assert all(c['exact_dac_match'] and c['neutral_tail'] for c in a['gameplay_effects']['effects'])
assert producer['cases']==10624 and producer['all_head_tail_pairs']==9216
assert producer['consumer_interleavings']==384 and producer['music_work_handoffs']==65
assert all(producer[k] for k in ('exact_memory','exact_spi_bursts','exact_repeat_eof','exact_music_handoff',
 'abi_preserved','idle_without_stack','head_published_after_bytes'))
assert producer['maximum_burst']==32 and producer['metrics']['all']['timed_cases']==10559
assert proof['compositor']['cases']==4800 and proof['compositor']['row_preparation_cases']==1800
assert proof['host_audio']['passed'] and proof['host_audio']['effects']==24
assert proof['mixer']['cases']==864 and proof['mixer']['hsync_body_cycles']==240
assert proof['headroom']['gains']==[32,88,88] and not proof['headroom']['wraparound']
assert proof['headroom']['all_16777216_production_inputs_bound']==[24,229]
baseline=(R/'build/asm-refill-before/BARBARIA.uze').read_bytes()
assert baseline[61952:]==rom[61952:],'Packed assets changed'
assert hashlib.sha256(baseline).hexdigest()==proof['before']['rom_sha256']==producer['baseline_sha256']
assert (R/'platform/sid.inc').read_bytes()==(R/'build/asm-refill-before/sid.inc').read_bytes(),'Synth algorithm changed'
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
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-refill-build.log').read_text())
assert (int(budget[1]),int(budget[2]))==(61416,3620)
evidence=R/'build/asm-refill-evidence';evidence.mkdir(exist_ok=True)
for k in ('producer','compositor','host_audio','mixer','headroom'):
 target=evidence/f'{k}.json';shutil.copyfile(R/paths[k],target);paths[k]=target.relative_to(R).as_posix()
for source in ('platform/audio.c','platform/audio_refill.s','default/Barbarian.lss'):
 shutil.copyfile(R/source,evidence/Path(source).name)
# The shared instruction model stops at its outer RET without charging it.
# Add that fixed cost to complete returning paths; SID work handoffs are untimed.
kernel={k:dict(cases=v['timed_cases'],before_cycles=v['before_cycles']+4*v['timed_cases'],
 after_cycles=v['after_cycles']+4*v['timed_cases']) for k,v in producer['metrics'].items()}
report=dict(published=False,target_50hz_achieved=False,hardware_tested=False,rom_sha256=sha,
 baseline_sha256=producer['baseline_sha256'],flash_bytes=int(budget[1]),static_sram_bytes=int(budget[2]),
 stack_watermark=n['stack_watermark'],spi=read('data/platform-layout.json'),assets_unchanged=True,
 synth_unchanged=True,producer_return_path_cycles=kernel,
 changes=['Move the two compressed effect FIFO producers to AVR assembly with ten saved registers',
 'Skip register saves when no effect bytes remain and the music gate requires no work',
 'Preserve guarded bursts, wraparound, repeats, EOF and head publication ordering'],
 timings_composed_render_return=timings,
 measurement_note='Matched 48-call traces with two warmups in the same workload order. Actual ComposeSpan hits identify composition and exclude cached swaps. Durations include interrupts and raster/SPI waits. Unit cycle totals include the outer RET but exclude SID-work handoffs and real SPI/raster/IRQ execution. Gains do not establish a steady 50 Hz renderer.',
 validation=paths,native_gameplay_cases=113,
 source_sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in
 ('platform/audio.c','platform/audio_refill.s','platform/sid.inc','tools/build_sfa.py',
 'tests/check_audio_refill_asm.py','tests/check_sfa_audio.py','tests/check_startup.py','tests/sfa_avr_model.py')})
for path in ('build/asm-refill-render-summary.json','build/render50-summary.json'):
 (R/path).write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_bytes','static_sram_bytes','stack_watermark','timings_composed_render_return')},indent=2))
