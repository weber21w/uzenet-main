"""Collect exact-ROM prepared-source-phase and transparent-pair evidence."""
from pathlib import Path
import hashlib,json,re,shutil,zipfile
R=Path(__file__).resolve().parents[1]
def read(path):return json.loads((R/path).read_text(encoding='utf-8'))
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
baseline=(R/'build/asm-phase-before/BARBARIA.uze').read_bytes();bsha=hashlib.sha256(baseline).hexdigest()
assert read('build/asm-phase-before/summary.json')['rom_sha256']==bsha
assert baseline[61952:]==rom[61952:],'Packed assets changed'
with zipfile.ZipFile(R/'build/publication-20261028-build19-final/barbarian-source-build19.zip') as z:
    assert z.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes()
compat=hashlib.sha256(b'Barbarian SFA2 video/audio v1\0')
for folder in (R,R/'network',R/'data',R/'platform',R/'platform/sfa2',R/'platform/kernel'):
    for path in sorted(folder.rglob('*') if folder in (R/'platform/sfa2',R/'platform/kernel') else folder.iterdir(),key=lambda p:p.as_posix()):
        if path.is_file() and path.suffix.lower() in ('.c','.h','.inc','.s','.dat'):
            compat.update(path.relative_to(R).as_posix().encode()+b'\0'+path.read_bytes())
assert (R/'default/sfa/network_compat.h').read_text().strip().endswith(','.join(map(str,compat.digest()[:4])))
room=re.search(r'Room test evidence: .*?(/build/network-room/[^\s]+)',(R/'build/asm-phase-network.log').read_text())[1][1:]
paths=dict(native='build/asm-phase-native/results.json',pause='build/pause-native/results.json',
    compositor='build/asm-compositor-check.json',history='build/prepare-history-check.json',
    real_blends='build/real-pose-blends-check.json',random_blends='build/blit-pairs-check.json',
    mixer='build/audio-check/three-mixer-checks.json',network=room+'/results.json',
    before='build/asm-phase-measured-before/results.json',after='build/asm-phase-transparent-measured/results.json')
p={k:read(v) for k,v in paths.items()}
for key in ('native','pause','compositor','history','real_blends','random_blends','mixer','network'):
    assert p[key]['passed'] and p[key]['rom_sha256']==sha,key
n=p['native'];assert len(n['avr_gameplay_cases'])==113
assert n['menus']['passed'] and n['scrolling']['passed'] and n['life_bars']['passed']
assert n['consistent_motion']['passed'] and n['drag']['maximum_pixel_jump']<=1
assert n['stack_watermark']['untouched_margin']>=128
assert n['sid_music']['final_underruns']==0 and n['avr_audio']['sfx_underruns']==[0,0]
assert n['combat_performance']['deadline_misses']==0
assert p['pause']['exact_frame_restored'] and p['pause']['background_and_blood_preserved']
assert p['network']['pause_menu']['passed'] and p['network']['music_underruns']==[0,0]
assert p['network']['matched_settled_checks']==5
assert p['compositor']['cases']==4800 and p['compositor']['row_preparation_cases']==1800
assert p['compositor']['row_exact_baseline_pixels_and_damage'] and p['compositor']['row_cursors_equivalent']
assert p['history']['row_calls']==38912 and p['history']['baseline_sha256']==bsha
assert p['history']['exact_row_geometry_and_damage'] and p['history']['equivalent_row_descriptors']
assert p['history']['prepared_source_phase'] and p['history']['equivalent_cursors']
blends=p['real_blends'];assert blends['cases']==24926 and blends['poses']==76 and blends['pairs']==139672
assert blends['whole_memory_exact'] and blends['independent_pixel_oracle'] and blends['zero_palette_contract']
assert blends['after_cycles']<blends['before_cycles'] and blends['baseline_sha256']==bsha
assert p['random_blends']['cases']==2000 and p['random_blends']['pixel_pairs']==24936
assert p['mixer']['cases']==864 and p['mixer']['hsync_body_cycles']==240
assert p['before']['rom_sha256']==bsha and p['after']['rom_sha256']==sha
old={t['mode']:t for t in p['before']['tests']};timings={}
for t in p['after']['tests']:
    b=old[t['mode']]
    for sample in (b,t):
        assert sample['endpoint']=='render-return' and sample['profile_window']=='timed-call-only'
        assert len(sample['evaluations'])==48
        assert sample['composed_frames']==sum(v['compose_span_calls']>0 for v in sample['evaluations'])
    assert t['composed_frames']==b['composed_frames']==(48 if t['mode'] in ('wound','poses') else 26)
    timings[t['mode']]=dict(before_ms=b['average_composed_ms'],after_ms=t['average_composed_ms'],
        improvement_percent=100*(1-t['average_composed_ms']/b['average_composed_ms']),
        before_maximum_ms=b['max_composed_ms'],after_maximum_ms=t['max_composed_ms'],
        composed_calls=t['composed_frames'],cached_swaps=t['cached_swap_frames'])
assert set(timings)=={'moving','wound','camera-live','poses'}
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-phase-transparent-build.log').read_text())
assert (int(budget[1]),int(budget[2]))==(61414,3621)
layout=read('data/platform-layout.json');assert layout['reserved']==130928 and layout['free']==144
evidence=R/'build/asm-phase-evidence';evidence.mkdir(exist_ok=True)
for key in ('pause','compositor','history','real_blends','random_blends','mixer'):
    target=evidence/(key+'.json');shutil.copyfile(R/paths[key],target);paths[key]=target.relative_to(R).as_posix()
sources=('platform/compositor.inc','platform/compositor.s','platform/blit_pairs.s',
    'resources/make-debug-sprites.py','tests/check_asm_compositor.py','tests/check_prepare_history.py',
    'tests/check_real_pose_blends.py','tools/profile_render.py','tools/summarize_phase_render.py',
    'docs/assembly-source-phase.md')
report=dict(passed=True,published=False,target_50hz_achieved=False,hardware_tested=False,
    rom_sha256=sha,baseline_sha256=bsha,flash_bytes=int(budget[1]),flash_free=61440-int(budget[1]),
    static_sram_bytes=int(budget[2]),stack_watermark=n['stack_watermark'],spi=layout,
    packed_assets_unchanged=True,canonical_gameplay_unchanged=True,temporary_row_bytes=5,
    span_saved_register_bytes=16,timings_composed_render_return=timings,validation=paths,
    measurement_note='Matched 48-call traces after two warmups, cached swaps excluded. All four means improve; camera mean is below 20 ms. Movement and pose changes still exceed the budget, and individual calls can be longer. Sustained 50 Hz drawing is not achieved.',
    source_sha256={path:hashlib.sha256((R/path).read_bytes()).hexdigest() for path in sources})
(R/'build/asm-phase-summary.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:report[k] for k in ('passed','rom_sha256','flash_bytes','static_sram_bytes',
    'stack_watermark','timings_composed_render_return')},indent=2))
