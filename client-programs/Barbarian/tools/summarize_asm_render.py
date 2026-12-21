"""Collect matching-ROM evidence for the assembly compositor."""
from pathlib import Path
import hashlib,json,re
R=Path(__file__).resolve().parents[1]
def read(name):return json.loads((R/name).read_text())
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
paths=dict(native='build/asm-rows-native/results.json',audio='build/asm-rows-audio/results.json',
 instructions='build/asm-compositor-check.json',pairs='build/blit-pairs-check.json',
 measurements='build/asm-rows-measured/results.json')
missing=[p for p in paths.values() if not (R/p).exists()]
if missing:
 print('Validation still running:',missing)
 raise SystemExit(0)
e={k:read(p) for k,p in paths.items()}
for k,v in e.items():
 assert v['rom_sha256']==sha,(k,v.get('rom_sha256'),sha)
 if k!='measurements':assert v['passed'],k
n=e['native'];a=e['audio'];i=e['instructions']
assert len(n['avr_gameplay_cases'])==113 and n['scrolling']['passed'] and n['menus']['passed']
assert n['stack_watermark']['untouched_margin']>=128
assert not n['sid_music']['final_underruns'] and not any(n['avr_audio']['sfx_underruns'])
assert a['gameplay_effects']['all_24'] and a['gameplay_effects']['both_lanes']
assert i['cases']==4800 and i['row_preparation_cases']==1800
rooms=[p for p in sorted((R/'build/network-room').glob('*/results.json'))
 if (v:=json.loads(p.read_text())).get('passed') and v.get('rom_sha256')==sha]
assert rooms
paths['network']=rooms[-1].relative_to(R).as_posix()
net=read(paths['network']);assert net['matched_settled_checks']==5 and not any(net['music_underruns'])
baseline_rom=(R/'build/asm-before/BARBARIA.uze').read_bytes()
assert rom[61952:]==baseline_rom[61952:],'Asset payload changed'
baseline=read('build/render50-resident-measured/results.json')
assert baseline['rom_sha256']==hashlib.sha256(baseline_rom).hexdigest()
before={v['mode']:v['average_render_ms'] for v in baseline['tests']}
timings={v['mode']:dict(before_ms=before[v['mode']],after_ms=v['average_render_ms'],
 maximum_ms=v['max_render_ms'],improvement_percent=100*(before[v['mode']]-v['average_render_ms'])/before[v['mode']])
 for v in e['measurements']['tests']}
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096', (R/'build/asm-rows-build.log').read_text())
report=dict(published=False,target_50hz_achieved=False,rom_sha256=sha,
 assembly_functions=['ComposeSpan','BarbBladeRow','BarbPrepareRows'],
 flash_bytes=int(budget[1]),static_sram_bytes=int(budget[2]),stack_watermark=n['stack_watermark'],
 spi=read('data/platform-layout.json'),assets_unchanged=True,
 timing_scope='Render entry through next input entry, including IRQ/audio/scheduler time; not measured presentation Hz',
 workload_timings=timings,validation=paths,hardware_tested=False,
 native_gameplay_cases=113,instruction_span_cases=4800,instruction_row_cases=1800,
 combat_performance=n['combat_performance'])
(R/'build/asm-render-summary.json').write_text(json.dumps(report,indent=2)+'\n')
old=R/'build/render50-summary.json'
if not (R/'build/render50-before-assembly-summary.json').exists():
 (R/'build/render50-before-assembly-summary.json').write_bytes(old.read_bytes())
old.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_bytes','static_sram_bytes','stack_watermark','workload_timings')},indent=2))
