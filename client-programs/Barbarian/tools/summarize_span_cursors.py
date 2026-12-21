"""Collect build-19-relative row cursor and span assembly measurements."""
from pathlib import Path
import hashlib,json,re,shutil,zipfile
R=Path(__file__).resolve().parents[1]
def read(path):return json.loads((R/path).read_text(encoding='utf-8'))
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
baseline=(R/'build/asm-render19-before/BARBARIA.uze').read_bytes();bsha=hashlib.sha256(baseline).hexdigest()
assert (R/'build/publication-20261028-build19-final/BARBARIA.UZE').read_bytes()==baseline
assert baseline[61952:]==rom[61952:],'Packed assets changed'
with zipfile.ZipFile(R/'build/publication-20261028-build19-final/barbarian-source-build19.zip') as z:
    assert z.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes()
paths=dict(native='build/asm-spans-native/results.json',pause='build/pause-native/results.json',
    compositor='build/asm-compositor-check.json',history='build/prepare-history-check.json',
    spans='build/span-merge-check.json',mixer='build/audio-check/three-mixer-checks.json',
    scaling='build/scaling-check/results.json',before='build/asm-render19-profile-before/results.json',
    after='build/asm-spans-measured/results.json',profile='build/asm-spans-call-profile/results.json')
room=re.search(r'Room test evidence: .*?(/build/network-room/[^\s]+)',(R/'build/asm-spans-network.log').read_text())[1][1:]
paths['network']=room+'/results.json'
p={k:read(v) for k,v in paths.items()}
for key in ('native','pause','compositor','history','spans','mixer','network'):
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
assert p['history']['exact_row_and_damage_memory'] and p['history']['equivalent_cursors']
assert p['history']['after_cycles']<p['history']['before_cycles']
assert p['spans']['cases']==12000 and p['spans']['exact_ordered_paint_calls']
assert p['spans']['after_cycles']<p['spans']['before_cycles']
assert p['mixer']['cases']==864 and p['mixer']['hsync_body_cycles']==240
assert p['scaling']['passed'] and p['scaling']['cases']==16416 and p['scaling']['wound_history_cases']==8640
assert p['before']['rom_sha256']==bsha and p['after']['rom_sha256']==sha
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
assert p['profile']['rom_sha256']==sha
for t in p['profile']['tests']:
    assert t['profile_window']=='timed-call-only'
    assert sum(v['cycles'] for v in t['functions'])==sum(t['render_cycles'])
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-spans-build.log').read_text())
assert (int(budget[1]),int(budget[2]))==(61382,3621)
layout=read('data/platform-layout.json');assert layout['reserved']==130928 and layout['free']==144
evidence=R/'build/asm-spans-evidence';evidence.mkdir(exist_ok=True)
for key in ('pause','compositor','history','spans','mixer','scaling'):
    target=evidence/(key+'.json');shutil.copyfile(R/paths[key],target);paths[key]=target.relative_to(R).as_posix()
sources=('platform/compositor.inc','platform/compositor.s','tests/check_asm_compositor.py',
    'tests/check_prepare_history.py','tests/check_span_merge.py','tools/profile_render.py',
    'tools/summarize_span_cursors.py','docs/assembly-span-cursors.md')
report=dict(passed=True,published=False,target_50hz_achieved=False,hardware_tested=False,
    rom_sha256=sha,baseline_sha256=bsha,flash_bytes=int(budget[1]),flash_free=61440-int(budget[1]),
    static_sram_bytes=int(budget[2]),stack_watermark=n['stack_watermark'],spi=layout,
    packed_assets_unchanged=True,canonical_gameplay_unchanged=True,
    timings_composed_render_return=timings,validation=paths,
    measurement_note='Matched 48-call traces, two warmups, cached swaps excluded. Wounds improve about 2.7%; movement is unchanged and camera/pose changes are mixed. This does not establish steady 50 Hz drawing.',
    source_sha256={path:hashlib.sha256((R/path).read_bytes()).hexdigest() for path in sources})
(R/'build/asm-span-cursor-summary.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:report[k] for k in ('passed','rom_sha256','flash_bytes','static_sram_bytes',
    'stack_watermark','timings_composed_render_return')},indent=2))
