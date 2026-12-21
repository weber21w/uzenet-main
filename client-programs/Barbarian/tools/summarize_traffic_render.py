"""Collect matching-ROM evidence for bounded repairs and retained HUD rows."""
from pathlib import Path
import hashlib,json,re
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text())
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
paths=dict(native='build/traffic-native/results.json',audio='build/traffic-audio/results.json',
 instructions='build/asm-compositor-check.json',pairs='build/blit-pairs-check.json',
 scaling='build/scaling-check/results.json',blood='build/blood-check.json',
 measurements='build/traffic-final-measured/results.json',
 pure_before='build/traffic-pure-before/results.json',pure_after='build/traffic-pure-after/results.json')
e={k:read(p) for k,p in paths.items()}
for k in ('native','audio','instructions','pairs'):
 assert e[k]['passed'] and e[k]['rom_sha256']==sha,k
for k in ('measurements','pure_after'):assert e[k]['rom_sha256']==sha,k
assert e['scaling']['passed'] and e['scaling']['wound_owner_histories']
assert e['blood']['passed'] and e['blood']['emitter_ownership']
n=e['native'];a=e['audio']
assert len(n['avr_gameplay_cases'])==113 and n['menus']['passed'] and n['scrolling']['passed']
assert n['life_bars']['passed'] and n['stack_watermark']['untouched_margin']>=128
assert not n['combat_performance']['deadline_misses']
assert not n['sid_music']['final_underruns'] and not any(n['avr_audio']['sfx_underruns'])
assert a['gameplay_effects']['all_24'] and a['gameplay_effects']['both_lanes']
rooms=[p for p in sorted((R/'build/network-room').glob('*/results.json'))
 if (v:=json.loads(p.read_text())).get('passed') and v.get('rom_sha256')==sha]
assert rooms
paths['network']=rooms[-1].relative_to(R).as_posix();net=read(paths['network'])
assert net['matched_settled_checks']==5 and not any(net['music_underruns'])
baseline_rom=(R/'build/traffic-before/BARBARIA.uze').read_bytes()
assert baseline_rom[61952:]==rom[61952:],'Asset payload changed'
baseline=read('build/asm-rows-measured/results.json')
baseline_sha=hashlib.sha256(baseline_rom).hexdigest()
assert baseline['rom_sha256']==e['pure_before']['rom_sha256']==baseline_sha
def compare(before,after,endpoint):
 old={t['mode']:t['average_render_ms'] for t in before['tests']}
 result={}
 for t in after['tests']:
  assert t.get('endpoint','next-input')==endpoint
  result[t['mode']]=dict(before_ms=old[t['mode']],after_ms=t['average_render_ms'],
   maximum_ms=t['max_render_ms'],improvement_percent=100*(old[t['mode']]-t['average_render_ms'])/old[t['mode']])
 return result
assert all(t['endpoint']=='render-return' for t in e['pure_before']['tests'])
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/traffic-final-build.log').read_text())
report=dict(published=False,target_50hz_achieved=False,rom_sha256=sha,baseline_sha256=baseline_sha,
 changes=['Conservative source/steel vertical repair bounds','Retained per-buffer life bars',
 'Per-fighter wound ownership in sprite/history flag bit 1','Palette cache ignores wound and sword-stain flags'],
 flash_bytes=int(budget[1]),static_sram_bytes=int(budget[2]),stack_watermark=n['stack_watermark'],
 spi=read('data/platform-layout.json'),assets_unchanged=True,hardware_tested=False,
 timings_through_next_input=compare(baseline,e['measurements'],'next-input'),
 timings_render_return=compare(e['pure_before'],e['pure_after'],'render-return'),
 timing_note='Return endpoint is verified against the caller CALL/RCALL in the ROM; includes IRQ/audio/raster waits inside rendering, excludes the subsequent scheduler wait. Camera-live retains live fighters.',
 validation=paths,native_gameplay_cases=113,combat_performance=n['combat_performance'])
for name in ('build/traffic-render-summary.json','build/render50-summary.json'):
 p=R/name
 if name.endswith('/render50-summary.json') and not (R/'build/render50-before-traffic-summary.json').exists():
  (R/'build/render50-before-traffic-summary.json').write_bytes(p.read_bytes())
 p.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_bytes','static_sram_bytes','stack_watermark','timings_render_return')},indent=2))
