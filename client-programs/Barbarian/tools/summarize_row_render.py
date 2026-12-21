"""Collect current-ROM evidence for bounded row traversal and row audio service."""
from pathlib import Path
import hashlib,json,re,shutil
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text())
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
paths=dict(native='build/row-tight-native/results.json',audio='build/row-tight-audio/results.json',
 instructions='build/asm-compositor-check.json',pairs='build/blit-pairs-check.json',
 scaling='build/scaling-check/results.json',before='build/row-range-before/results.json',
 after='build/row-tight-measured/results.json')
e={k:read(p) for k,p in paths.items()}
for k in ('native','audio','instructions','pairs'):
 assert e[k]['passed'] and e[k]['rom_sha256']==sha,k
assert e['after']['rom_sha256']==sha and e['scaling']['passed']
n=e['native'];a=e['audio'];ins=e['instructions']
assert len(n['avr_gameplay_cases'])==113 and n['menus']['passed'] and n['scrolling']['passed']
assert n['life_bars']['passed'] and n['stack_watermark']['untouched_margin']>=128
assert not n['combat_performance']['deadline_misses']
assert not n['sid_music']['final_underruns'] and not any(n['avr_audio']['sfx_underruns'])
assert a['gameplay_effects']['all_24'] and a['gameplay_effects']['both_lanes']
assert not a['sid_music']['final_underruns']
assert ins['cases']==4800 and ins['row_preparation_cases']==1800 and ins['row_range_cases']==2400
assert (R/'build/row-range-before/BARBARIA.uze').read_bytes()[61952:]==rom[61952:]
rooms=[p for p in sorted((R/'build/network-room').glob('*/results.json'))
 if (v:=json.loads(p.read_text())).get('passed') and v.get('rom_sha256')==sha]
assert rooms,'No matching-ROM room test'
paths['network']=rooms[-1].relative_to(R).as_posix();net=read(paths['network'])
assert net['matched_settled_checks']==5 and not any(net['music_underruns'])
old={t['mode']:t for t in e['before']['tests']};timings={}
for t in e['after']['tests']:
 assert t['endpoint']==old[t['mode']]['endpoint']=='render-return'
 before=old[t['mode']]['average_render_ms'];after=t['average_render_ms']
 timings[t['mode']]=dict(before_ms=before,after_ms=after,maximum_ms=t['max_render_ms'],
  improvement_percent=100*(before-after)/before)
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/row-tight-build.log').read_text())
symbols={v[-1]:int(v[0],16) for line in (R/'default/Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
assert symbols['BarbRowRange']==0x57e and symbols['audio_music_delta']==0x600
assert '0x000000000000057e       0x7e' in (R/'default/Barbarian.map').read_text()
# Keep this pass's evidence independent of generic test output names.
proof=R/'build/row-evidence';proof.mkdir(exist_ok=True)
for k in ('instructions','pairs','scaling'):
 target=proof/f'{k}.json';shutil.copyfile(R/paths[k],target);paths[k]=target.relative_to(R).as_posix()
sources=('platform/compositor.s','platform/compositor.inc','platform/graphics_bus.s','tools/build_sfa.py')
report=dict(published=False,target_50hz_achieved=False,hardware_tested=False,rom_sha256=sha,
 baseline_sha256=e['before']['rom_sha256'],flash_bytes=int(budget[1]),static_sram_bytes=int(budget[2]),
 stack_watermark=n['stack_watermark'],spi=read('data/platform-layout.json'),assets_unchanged=True,
 changes=['Assembly union of current/old visible row ranges; full wound-owner canvases',
 'First row visit advances clipped or transparent source headers at any screen y',
 'Shared assembly register-restoration tails',
 '126-byte range helper placed in existing pre-mixer alignment gap',
 'Audio serviced once per bounded world row, with all SPI raster guards retained',
 'Byte-sized span-merge arithmetic for bounded row offsets'],
 timings_render_return=timings,validation=paths,native_gameplay_cases=113,
 source_sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in sources},
 timing_note='12 measured snapshots after 2 warmups per mode; verified caller return endpoint including interrupts/audio/raster waits. Ordinary averages below 20 ms do not establish fresh 50 Hz presentation: ordinary maxima exceed 30 ms and wound averages exceed 30 ms.')
for name in ('build/row-render-summary.json','build/render50-summary.json'):
 (R/name).write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_bytes','static_sram_bytes','stack_watermark','timings_render_return')},indent=2))
