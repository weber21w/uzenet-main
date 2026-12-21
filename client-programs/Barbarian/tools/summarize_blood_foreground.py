"""Collect exact-release evidence for foreground blood, compact HUD and audio."""
from pathlib import Path
import hashlib,json,re,shutil,zipfile
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text(encoding='utf-8'))
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
paths=dict(native='build/blood-fg-native/results.json',audio='build/blood-fg-audio/results.json',
 hud='build/hud-asm-check.json',producer='build/audio-refill-asm-check.json',
 compositor='build/asm-compositor-check.json',blood_asm='build/blood-foreground-asm-check.json',
 blood='build/blood-check.json',scaling='build/scaling-check/results.json',
 mixer='build/audio-check/three-mixer-checks.json',headroom='build/audio-check/mix-headroom.json',
 host_audio='build/audio-check/sfa-results.json',before='build/hud-measured/results.json',
 after='build/blood-fg-measured/results.json',camera='build/release18-camera/results.json',
 walking='build/walking-comparison.json',network_summary='build/network-validation-summary.json')
p={k:read(v) for k,v in paths.items()}
for k in ('native','audio','hud','producer','compositor','blood_asm','mixer','headroom','camera','walking','network_summary'):
 assert p[k]['passed'] and p[k]['rom_sha256']==sha,k
n=p['native'];a=p['audio'];h=p['hud'];bars=n['life_bars'];b=p['blood'];ba=p['blood_asm'];prod=p['producer']
assert len(n['avr_gameplay_cases'])==113 and n['menus']['passed'] and n['scrolling']['passed']
assert bars['passed'] and bars['scanlines']==3 and bars['slot_values']==[198,198,118,118]
assert bars['both_hud_buffers'] and bars['freed_rows_show_background'] and bars['unchanged_retained']
assert n['stack_watermark']['untouched_margin']>=128
assert not n['combat_performance']['deadline_misses'] and not n['sid_music']['final_underruns']
assert not any(n['avr_audio']['sfx_underruns'])
assert a['gameplay_effects']['all_24'] and a['gameplay_effects']['both_lanes'] and not a['sid_music']['final_underruns']
assert all(c['exact_dac_match'] and c['neutral_tail'] for c in a['gameplay_effects']['effects'])
assert h['cases']==114920 and h['rows']==3 and h['both_buffers_exact'] and h['abi_preserved']
assert h['idle_without_stack'] and h['unchanged_without_writes'] and h['changed_player_bytes']==144
assert h['p1_drains_left'] and h['p2_drains_right'] and h['background_rows_3_4_preserved']
assert prod['cases']==10624 and prod['all_head_tail_pairs']==9216 and prod['consumer_interleavings']==384
assert all(prod[k] for k in ('exact_memory','exact_spi_bursts','exact_repeat_eof','exact_music_handoff',
 'abi_preserved','idle_without_stack','head_published_after_bytes'))
assert ba['cases']==1320 and ba['contour_cases']==1792 and ba['whole_spi_memory_exact']
assert ba['actual_blood_and_contour_instructions'] and ba['abi_preserved']
assert b['passed'] and b['foreground_cases']==11880 and b['foreground_occlusion']
assert b['interior_foreground_reads']==0 and b['foreground_byte_alignment'] and b['source_rows_below_118']
assert p['compositor']['cases']==4800 and p['compositor']['row_preparation_cases']==1800
assert p['mixer']['cases']==864 and p['mixer']['hsync_body_cycles']==240
assert p['headroom']['gains']==[32,88,88] and not p['headroom']['wraparound']
assert p['headroom']['all_16777216_production_inputs_bound']==[24,229]
assert p['host_audio']['passed'] and p['host_audio']['effects']==24
assert p['scaling']['passed'] and p['scaling']['wound_history_cases']==8640
assert p['scaling']['blood_only_prepared_rows']==94 and p['scaling']['high_head_above_24_preserved']
baseline=(R/'build/blood-fg-before/BARBARIA.uze').read_bytes()
assert hashlib.sha256(baseline).hexdigest()==p['before']['rom_sha256']
assert baseline[61952:]==rom[61952:],'Packed assets changed'
with zipfile.ZipFile(R/'build/publication-20261028-build17/barbarian-source-build17.zip') as z:
 assert z.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes()
 assert z.read('uzebox-master/demos/Barbarian/platform/sid.inc')==(R/'platform/sid.inc').read_bytes()
assert p['after']['rom_sha256']==sha
rooms=[v for f in sorted((R/'build/network-room').glob('*/results.json'))
 if (v:=json.loads(f.read_text())).get('passed') and v.get('rom_sha256')==sha]
assert rooms and rooms[-1]['matched_settled_checks']==5 and not any(rooms[-1]['music_underruns'])
old={t['mode']:t for t in p['before']['tests']};timings={}
for t in p['after']['tests']:
 before=old[t['mode']]
 for sample in (before,t):
  assert sample['endpoint']=='render-return' and len(sample['evaluations'])==48
  assert sample['composed_frames']==sum(v['compose_span_calls']>0 for v in sample['evaluations'])
 assert t['composed_frames']==before['composed_frames']==(48 if t['mode'] in ('wound','poses') else 26)
 timings[t['mode']]=dict(before_ms=before['average_composed_ms'],after_ms=t['average_composed_ms'],
  before_maximum_ms=before['max_composed_ms'],after_maximum_ms=t['max_composed_ms'],
  composed_calls=t['composed_frames'],cached_swaps=t['cached_swap_frames'])
assert set(timings)=={'moving','wound','camera-live','poses'}
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/blood-fg-build.log').read_text())
assert (int(budget[1]),int(budget[2]))==(61414,3618)
evidence=R/'build/blood-fg-evidence';evidence.mkdir(exist_ok=True)
for k in ('hud','producer','compositor','blood_asm','blood','scaling','mixer','headroom','host_audio'):
 target=evidence/f'{k}.json';shutil.copyfile(R/paths[k],target);paths[k]=target.relative_to(R).as_posix()
report=dict(passed=True,published=False,target_50hz_achieved=False,hardware_tested=False,rom_sha256=sha,
 baseline_sha256=p['before']['rom_sha256'],flash_bytes=int(budget[1]),static_sram_bytes=int(budget[2]),
 stack_watermark=n['stack_watermark'],spi=read('data/platform-layout.json'),assets_unchanged=True,
 canonical_gameplay_unchanged=True,synth_unchanged=True,hud=h,blood=b,blood_asm=ba,producer=prod,
 timings_composed_render_return=timings,validation=paths,native_gameplay_cases=113,
 changes=['Blood uses the same foreground boundaries as actors, for airborne and permanent deposits',
 'Interior stamps add no foreground SPI reads; edge rows read one packed contour byte',
 'Odd column boundaries round inward by at most one blood pixel; no redraw or new buffers',
 'Share AVR contour decoding between blood and sprites',
 'Store existing audio producer arrays in one explicitly checked 18-byte layout for relative AVR loads',
 'Includes compact three-row staggered HUD and assembly audio FIFO producer since public build 17'],
 measurement_note='Matched 48-call traces with two warmups, excluding cached swaps. Ordinary draw means are effectively unchanged by foreground blood clipping. No steady 50 fresh images/second claim. SPI and SRAM reservations do not grow.',
 source_sha256={f:hashlib.sha256((R/f).read_bytes()).hexdigest() for f in
 ('Barbarian.c','platform/main.c','platform/fighters.inc','platform/compositor.inc','platform/compositor.s',
 'platform/hud.h','platform/blood.inc','platform/foreground.inc','platform/audio.c','platform/audio_refill.s',
 'platform/sid.inc','tools/build_sfa.py','tests/check_blood.py','tests/check_blood_foreground_asm.py',
 'tests/check_hud_asm.py','tests/check_audio_refill_asm.py','tests/check_sfa_audio.py','tests/check_scaling.py',
 'tests/check_startup.py','tests/sfa_avr_model.py')})
for f in ('build/blood-foreground-render-summary.json','build/render50-summary.json'):
 (R/f).write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_bytes','static_sram_bytes','stack_watermark','timings_composed_render_return')},indent=2))
