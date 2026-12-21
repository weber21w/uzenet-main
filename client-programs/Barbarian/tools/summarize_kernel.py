"""Collect the exact-ROM local-kernel optimization checkpoint."""
from pathlib import Path
import hashlib,json,re,shutil
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text(encoding='utf-8'))
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
paths=dict(native='build/kernel-native/results.json',audio='build/kernel-audio/results.json',
 controllers='build/kernel-controller-check.json',guard='build/graphics-guard-check.json',
 compositor='build/asm-compositor-check.json',blood_asm='build/blood-foreground-asm-check.json',
 producer='build/audio-refill-asm-check.json',mixer='build/audio-check/three-mixer-checks.json',
 before='build/blood-fg-measured/results.json',after='build/kernel-measured/results.json')
p={k:read(v) for k,v in paths.items()}
for k in ('native','audio','controllers','guard','compositor','blood_asm','producer','mixer'):
 assert p[k]['passed'] and p[k]['rom_sha256']==sha,k
n=p['native'];a=p['audio'];c=p['controllers'];g=p['guard']
assert len(n['avr_gameplay_cases'])==113 and n['menus']['passed'] and n['scrolling']['passed']
assert n['life_bars']['scanlines']==3 and n['life_bars']['both_hud_buffers']
assert len(n['debug_decap'])==2 and all(v['head_pool'] and v['gnome'] for v in n['debug_decap'])
assert n['stack_watermark']['untouched_margin']>=128
assert not n['combat_performance']['deadline_misses'] and not n['sid_music']['final_underruns']
assert not any(n['avr_audio']['sfx_underruns'])
assert a['gameplay_effects']['all_24'] and a['gameplay_effects']['both_lanes']
assert all(v['exact_dac_match'] and v['neutral_tail'] for v in a['gameplay_effects']['effects'])
assert c['cases']==8330 and c['controller_bits']==16 and c['accumulator_bits']==8
assert all(c[k] for k in ('full_words_exact','connection_status_exact','reset_chord_exact',
 'interrupts_unchanged','abi_preserved','shared_kernel_unchanged'))
assert g['cases']==72115 and g['exact_wait_decisions'] and g['geometry_initialization_checked']
assert g['no_io_interrupt_or_stack_changes'] and g['abi_preserved']
assert p['compositor']['cases']==4800 and p['blood_asm']['whole_spi_memory_exact']
assert p['producer']['cases']==10624 and p['producer']['exact_memory']
assert p['mixer']['cases']==864 and p['mixer']['hsync_body_cycles']==240
baseline=(R/'build/kernel-before/BARBARIA.uze').read_bytes()
bsha=hashlib.sha256(baseline).hexdigest()
assert bsha==p['before']['rom_sha256']==c['baseline_sha256']==g['baseline_sha256']
assert baseline[61952:]==rom[61952:],'Packed assets changed'
assert p['after']['rom_sha256']==sha
published=R/'build/publication-20261028-build18'
assert (published/'BARBARIA.UZE').read_bytes()==baseline
with __import__('zipfile').ZipFile(published/'barbarian-source-build18.zip') as z:
 assert z.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes()
rooms=[f for f in sorted((R/'build/network-room').glob('*/results.json'))
 if (v:=json.loads(f.read_text())).get('passed') and v.get('rom_sha256')==sha]
assert rooms;paths['network']=rooms[-1].relative_to(R).as_posix();net=read(paths['network'])
assert net['matched_settled_checks']==5 and not any(net['music_underruns'])
old={t['mode']:t for t in p['before']['tests']};timings={}
for t in p['after']['tests']:
 b=old[t['mode']]
 for sample in (b,t):
  assert sample['endpoint']=='render-return' and len(sample['evaluations'])==48
  assert sample['composed_frames']==sum(v['compose_span_calls']>0 for v in sample['evaluations'])
 assert t['composed_frames']==b['composed_frames']==(48 if t['mode'] in ('wound','poses') else 26)
 timings[t['mode']]=dict(before_ms=b['average_composed_ms'],after_ms=t['average_composed_ms'],
  before_maximum_ms=b['max_composed_ms'],after_maximum_ms=t['max_composed_ms'],
  composed_calls=t['composed_frames'],cached_swaps=t['cached_swap_frames'])
assert set(timings)=={'moving','wound','camera-live','poses'}
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/kernel-build.log').read_text())
assert (int(budget[1]),int(budget[2]))==(61370,3618)
evidence=R/'build/kernel-evidence';evidence.mkdir(exist_ok=True)
for k in ('controllers','guard','compositor','blood_asm','producer','mixer'):
 target=evidence/f'{k}.json';shutil.copyfile(R/paths[k],target);paths[k]=target.relative_to(R).as_posix()
sources=['tools/build_sfa.py','tools/prepare_sfa.py','platform/graphics_bus.s',
 'platform/main.c','Barbarian.c','tests/check_kernel_controllers.py','tests/check_graphics_guard.py']
sources += [v.relative_to(R).as_posix() for v in sorted((R/'platform/kernel').rglob('*')) if v.is_file()]
report=dict(passed=True,published=False,target_50hz_achieved=False,hardware_tested=False,
 rom_sha256=sha,baseline_sha256=bsha,flash_bytes=int(budget[1]),flash_bytes_saved=44,
 static_sram_bytes=int(budget[2]),stack_watermark=n['stack_watermark'],spi=read('data/platform-layout.json'),
 assets_unchanged=True,canonical_gameplay_unchanged=True,shared_kernel_unchanged=True,
 local_kernel='platform/kernel',controllers=c,guard=g,validation=paths,
 timings_composed_render_return=timings,
 measurement_note='Matched 48-call traces with two warmups and cached swaps excluded. Whole-render changes are small and mixed, including a 0.9% movement slowdown and 2.4% pose-change improvement. Unit cycle savings do not remove the raster wait or establish a steady 50 Hz renderer.',
 source_sha256={v:hashlib.sha256((R/v).read_bytes()).hexdigest() for v in sources})
for f in ('build/kernel-render-summary.json','build/render50-summary.json'):
 (R/f).write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_bytes','static_sram_bytes','stack_watermark','timings_composed_render_return')},indent=2))
