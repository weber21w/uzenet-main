"""Collect current-ROM evidence for the column and blade assembly fast paths."""
from pathlib import Path
import hashlib,json,re
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text())
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
paths=dict(native='build/asm-interior-native/results.json',audio='build/asm-interior-audio/results.json',
 instructions='build/asm-compositor-check.json',scaling='build/scaling-check/results.json',
 before='build/traffic-pure-after/results.json',after='build/asm-interior-final-measured/results.json')
e={k:read(p) for k,p in paths.items()}
for k in ('native','audio','instructions'):
 assert e[k]['passed'] and e[k]['rom_sha256']==sha,k
assert e['after']['rom_sha256']==sha and e['scaling']['passed']
n=e['native'];a=e['audio'];ins=e['instructions']
assert len(n['avr_gameplay_cases'])==113 and n['menus']['passed'] and n['scrolling']['passed']
assert n['life_bars']['passed'] and n['stack_watermark']['untouched_margin']>=128
assert not n['combat_performance']['deadline_misses']
assert not n['sid_music']['final_underruns'] and not any(n['avr_audio']['sfx_underruns'])
assert a['gameplay_effects']['all_24'] and a['gameplay_effects']['both_lanes']
assert ins['cases']==4800 and ins['row_preparation_cases']==1800
assert ins['interior_mask_read_elision'] and ins['empty_blade_fast_path']
assert (R/'build/asm-next-before/BARBARIA.uze').read_bytes()[61952:]==rom[61952:]
old={t['mode']:t for t in e['before']['tests']};timings={}
for t in e['after']['tests']:
 assert t['endpoint']==old[t['mode']]['endpoint']=='render-return'
 before=old[t['mode']]['average_render_ms'];after=t['average_render_ms']
 timings[t['mode']]=dict(before_ms=before,after_ms=after,maximum_ms=t['max_render_ms'],
  improvement_percent=100*(before-after)/before)
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-interior-final-build.log').read_text())
report=dict(published=False,target_50hz_achieved=False,hardware_tested=False,rom_sha256=sha,
 baseline_sha256=e['before']['rom_sha256'],flash_bytes=int(budget[1]),static_sram_bytes=int(budget[2]),
 stack_watermark=n['stack_watermark'],spi=read('data/platform-layout.json'),assets_unchanged=True,
 changes=['Skip SPI foreground-mask reads for spans inside the packed column bounds',
 'Return from exhausted blade cursors before saving callee registers'],
 timings_render_return=timings,validation=paths,native_gameplay_cases=113,
 timing_note='12 measured snapshots after 2 warmups per mode; verified caller return endpoint, including raster waits, audio and interrupts inside the renderer. No guaranteed fresh 50 Hz presentation.')
for name in ('build/interior-render-summary.json','build/render50-summary.json'):
 (R/name).write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_bytes','static_sram_bytes','timings_render_return')},indent=2))
