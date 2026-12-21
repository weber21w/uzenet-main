"""Collect final-ROM evidence for the compact, staggered health display."""
from pathlib import Path
import hashlib,json,re,shutil,zipfile
R=Path(__file__).resolve().parents[1]
def read(path):return json.loads((R/path).read_text(encoding='utf-8'))
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
paths=dict(native='build/hud-native/results.json',audio='build/hud-audio/results.json',
 hud='build/hud-asm-check.json',compositor='build/asm-compositor-check.json',
 scaling='build/scaling-check/results.json',mixer='build/audio-check/three-mixer-checks.json',
 before='build/asm-refill-measured/results.json',after='build/hud-measured/results.json')
proof={k:read(v) for k,v in paths.items()}
for k in ('native','audio','hud','compositor','mixer'):
 assert proof[k]['passed'] and proof[k]['rom_sha256']==sha,k
n=proof['native'];a=proof['audio'];hud=proof['hud'];bars=n['life_bars']
assert len(n['avr_gameplay_cases'])==113 and n['menus']['passed'] and n['scrolling']['passed']
assert bars['passed'] and bars['scanlines']==3 and bars['slot_values']==[198,198,118,118]
assert bars['both_hud_buffers'] and bars['freed_rows_show_background'] and bars['unchanged_retained']
assert n['stack_watermark']['untouched_margin']>=128
assert not n['combat_performance']['deadline_misses'] and not n['sid_music']['final_underruns']
assert not any(n['avr_audio']['sfx_underruns'])
assert a['gameplay_effects']['all_24'] and a['gameplay_effects']['both_lanes'] and not a['sid_music']['final_underruns']
assert all(c['exact_dac_match'] and c['neutral_tail'] for c in a['gameplay_effects']['effects'])
assert hud['cases']==114920 and hud['rows']==3 and hud['both_buffers_exact'] and hud['abi_preserved']
assert hud['idle_without_stack'] and hud['unchanged_without_writes'] and hud['changed_player_bytes']==144
assert hud['p1_drains_left'] and hud['p2_drains_right'] and hud['background_rows_3_4_preserved']
assert proof['compositor']['cases']==4800 and proof['compositor']['row_preparation_cases']==1800
assert proof['mixer']['cases']==864 and proof['mixer']['hsync_body_cycles']==240
assert proof['scaling']['passed'] and proof['scaling']['wound_history_cases']==8640
assert proof['scaling']['blood_only_prepared_rows']==94 and proof['scaling']['high_head_above_24_preserved']
baseline=(R/'build/hud-before/BARBARIA.uze').read_bytes()
assert baseline[61952:]==rom[61952:],'Packed assets changed'
assert hashlib.sha256(baseline).hexdigest()==proof['before']['rom_sha256']
with zipfile.ZipFile(R/'build/publication-20261028-build17/barbarian-source-build17.zip') as z:
 assert z.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes(),'Canonical gameplay source changed'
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
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/hud-build.log').read_text())
assert (int(budget[1]),int(budget[2]))==(61438,3618)
evidence=R/'build/hud-evidence';evidence.mkdir(exist_ok=True)
for k in ('hud','compositor','scaling','mixer'):
 target=evidence/f'{k}.json';shutil.copyfile(R/paths[k],target);paths[k]=target.relative_to(R).as_posix()
for source in ('platform/fighters.inc','platform/compositor.inc','platform/compositor.s','platform/hud.h','default/Barbarian.lss'):
 shutil.copyfile(R/source,evidence/Path(source).name)
report=dict(published=False,target_50hz_achieved=False,hardware_tested=False,rom_sha256=sha,
 baseline_sha256=proof['before']['rom_sha256'],flash_bytes=int(budget[1]),static_sram_bytes=int(budget[2]),
 stack_watermark=n['stack_watermark'],spi=read('data/platform-layout.json'),assets_unchanged=True,
 canonical_gameplay_unchanged=True,hud=hud,timings_composed_render_return=timings,
 changes=['Three-row steel background with blood-red gauges and outward drain',
 'P1/rest/P2/rest updates, only on changed life; both fixed buffers updated together',
 'Restore two visible background rows and retire redundant per-buffer health caches',
 'Bound death-mask preparation to affected rows while retaining high actor/head bounds'],
 measurement_note='Matched 48-call traces with two warmups. Actual ComposeSpan hits identify composition and exclude cached swaps. Ordinary means are essentially unchanged; health-change traffic is reduced from 800 bytes for both old HUD buffers to 144 bytes per changed player. Death-only row preparation falls from 128 rows to 94 when no actor extends outside the blood band. No blanket top-third cutoff is used.',
 validation=paths,native_gameplay_cases=113,preview='build/hud-preview.png',
 source_sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in
 ('platform/main.c','platform/fighters.inc','platform/compositor.inc','platform/compositor.s','platform/hud.h',
 'tests/check_hud_asm.py','tests/check_startup.py','tests/check_scaling.py')})
for path in ('build/hud-render-summary.json','build/render50-summary.json'):
 (R/path).write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_bytes','static_sram_bytes','stack_watermark','timings_composed_render_return')},indent=2))
