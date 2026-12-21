"""Collect matching-ROM proof for source-row repairs and SID LUT removal."""
from pathlib import Path
import hashlib,json,re,shutil
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text())
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
paths=dict(native='build/row-shape-native/results.json',audio='build/row-shape-audio/results.json',
 instructions='build/asm-compositor-check.json',pairs='build/blit-pairs-check.json',
 mixer='build/audio-check/three-mixer-checks.json',tables='build/sid-table-check.json',
 scaling='build/scaling-check/results.json',before='build/row-shape-long-before/results.json',
 after='build/row-shape-complete-measured/results.json')
e={k:read(p) for k,p in paths.items()}
for k in ('native','audio','instructions','pairs','mixer','tables'):
 assert e[k]['passed'] and e[k]['rom_sha256']==sha,k
n=e['native'];a=e['audio'];ins=e['instructions']
assert len(n['avr_gameplay_cases'])==113 and n['menus']['passed'] and n['scrolling']['passed']
assert n['life_bars']['passed'] and n['stack_watermark']['untouched_margin']>=128
assert not n['combat_performance']['deadline_misses']
assert not n['sid_music']['final_underruns'] and not any(n['avr_audio']['sfx_underruns'])
assert a['gameplay_effects']['all_24'] and a['gameplay_effects']['both_lanes']
assert not a['sid_music']['final_underruns']
assert ins['cases']==4800 and ins['row_preparation_cases']==1800 and ins['row_range_cases']==2400
assert ins['same_pose_row_repairs']>=100
assert e['scaling']['passed'] and e['scaling']['wound_history_cases']==8640
assert e['pairs']['max_batch_cycles']==723 and e['mixer']['cases']==864
assert e['mixer']['hsync_body_cycles']==240 and e['tables']['flash_reclaimed']==512
assert e['tables']['active_aux_tables_unchanged'] and e['tables']['adpcm_fallback_tables_exact']
baseline=(R/'build/row-shape-before/BARBARIA.uze').read_bytes()
assert baseline[61952:]==rom[61952:],'Packed assets changed'
assert hashlib.sha256(baseline).hexdigest()==e['before']['rom_sha256']
assert e['after']['rom_sha256']==sha
rooms=[p for p in sorted((R/'build/network-room').glob('*/results.json'))
 if (v:=json.loads(p.read_text())).get('passed') and v.get('rom_sha256')==sha]
assert rooms
paths['network']=rooms[-1].relative_to(R).as_posix();net=read(paths['network'])
assert net['matched_settled_checks']==5 and not any(net['music_underruns'])
old={t['mode']:t for t in e['before']['tests']};composed={};all_calls={}
for t in e['after']['tests']:
 b=old[t['mode']]
 for sample in (b,t):
  assert sample['endpoint']=='render-return' and len(sample['evaluations'])==48
  assert sample['composed_frames']+sample['cached_swap_frames']+sample['retained_frames']==48
  assert sample['composed_frames']==sum(v['compose_span_calls']>0 for v in sample['evaluations'])
  assert not sample['retained_frames']
 assert t['composed_frames']==b['composed_frames']==(48 if t['mode']=='wound' else 26)
 before=b['average_composed_ms'];after=t['average_composed_ms']
 composed[t['mode']]=dict(before_ms=before,after_ms=after,maximum_ms=t['max_composed_ms'],
  improvement_percent=100*(before-after)/before,composed_calls=t['composed_frames'],
  cached_swaps=t['cached_swap_frames'],front_retains=t['retained_frames'])
 all_calls[t['mode']]=dict(before_ms=b['average_evaluation_ms'],after_ms=t['average_evaluation_ms'])
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/row-shape-complete-build.log').read_text())
symbols={v[-1]:int(v[0],16) for line in (R/'default/Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
assert symbols['BarbRowRange']==0x57e and symbols['audio_aux_delta']==0x600 and symbols['audio_aux_next']==0x800
assert 'audio_music_delta' not in symbols and 'audio_music_next' not in symbols
proof=R/'build/row-shape-evidence';proof.mkdir(exist_ok=True)
for k in ('instructions','pairs','mixer','tables','scaling'):
 target=proof/f'{k}.json';shutil.copyfile(R/paths[k],target);paths[k]=target.relative_to(R).as_posix()
sources=('platform/compositor.s','platform/compositor.inc','platform/blit_pairs.s',
 'platform/sfa2/mixer/generated/three_luts.inc','tests/check_asm_compositor.py','tests/check_sid_tables.py')
report=dict(published=False,target_50hz_achieved=False,hardware_tested=False,rom_sha256=sha,
 baseline_sha256=e['before']['rom_sha256'],flash_bytes=int(budget[1]),static_sram_bytes=int(budget[2]),
 stack_watermark=n['stack_watermark'],spi=read('data/platform-layout.json'),assets_unchanged=True,
 changes=['Reuse raw cached source-row bounds when old/current pose and y match',
 'Preserve wide repair inside wound band and verify header height outside it',
 'Carry-linked crossing-byte pair extraction saves three cycles',
 'Omit unused ADPCM4 music tables in SID build; non-SID tables remain exact'],
 timings_composed_render_return=composed,timings_all_evaluations=all_calls,
 measurement_note='Matched 48-call traces after two warmups; composition-only means count actual ComposeSpan hits. Cached swaps and front retains are separated. Includes render-entry-to-verified-return audio/IRQ/raster waits. Not a 50 Hz guarantee.',
 validation=paths,native_gameplay_cases=113,
 source_sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in sources})
for name in ('build/row-shape-render-summary.json','build/render50-summary.json'):
 (R/name).write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_bytes','static_sram_bytes','stack_watermark','timings_composed_render_return')},indent=2))
