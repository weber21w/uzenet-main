"""Collect exact-ROM linear-scanout, actor setup and old-bound-cache evidence."""
from pathlib import Path
import hashlib,json,re,shutil,zipfile
R=Path(__file__).resolve().parents[1]
def read(path):return json.loads((R/path).read_text(encoding='utf-8'))
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
baseline=(R/'build/asm-cache-before/BARBARIA.uze').read_bytes();bsha=hashlib.sha256(baseline).hexdigest()
assert read('build/asm-cache-before/summary.json')['rom_sha256']==bsha
assert baseline[61952:]==rom[61952:],'Packed assets changed'
with zipfile.ZipFile(R/'build/publication-20261028-build19-final/barbarian-source-build19.zip') as z:
    assert z.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes()
compat=hashlib.sha256(b'Barbarian SFA2 video/audio v1\0')
for folder in (R,R/'network',R/'data',R/'platform',R/'platform/sfa2',R/'platform/kernel'):
    for path in sorted(folder.rglob('*') if folder in (R/'platform/sfa2',R/'platform/kernel') else folder.iterdir(),key=lambda p:p.as_posix()):
        if path.is_file() and path.suffix.lower() in ('.c','.h','.inc','.s','.dat'):
            compat.update(path.relative_to(R).as_posix().encode()+b'\0'+path.read_bytes())
assert (R/'default/sfa/network_compat.h').read_text().strip().endswith(','.join(map(str,compat.digest()[:4])))
room=re.search(r'Room test evidence: .*?(/build/network-room/[^\s]+)',(R/'build/asm-bounds-final-network.log').read_text())[1][1:]
paths=dict(native='build/asm-bounds-final-native/results.json',pause='build/pause-native/results.json',
    scanout='build/linear-scanout-check.json',actors='build/actor-preparation-check.json',
    bounds='build/history-bounds-check.json',frame_setup='build/frame-setup-check.json',
    compositor='build/asm-compositor-check.json',pause_asm='build/pause-asm-check.json',
    snapshot='build/pause-snapshot-check.json',mixer='build/audio-check/three-mixer-checks.json',
    network=room+'/results.json',before='build/asm-phase-transparent-measured/results.json',
    after='build/asm-bounds-final-measured/results.json',profile='build/asm-bounds-final-profile/results.json')
p={key:read(path) for key,path in paths.items()}
for key in paths.keys()-{'before','after','profile'}:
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
assert p['scanout']['cases']==56 and p['scanout']['rows']==7168
assert p['scanout']['exact_spi_and_dac_cycles'] and p['scanout']['baseline_sha256']==bsha
assert p['actors']['cases']==2400 and p['actors']['exact_whole_memory']
assert p['actors']['bounded_80_byte_reads'] and p['actors']['independent_asset_and_palette_oracle']
bounds=p['bounds'];assert bounds['commit_cases']==760 and bounds['row_calls']==38912
assert bounds['repair_bytes']==77468 and bounds['previous_canvas_bytes']==111326
assert bounds['independent_damage_oracle'] and bounds['exact_bound_commits']
assert p['frame_setup']['present_cases']==56 and p['frame_setup']['blade_cases']==380
assert p['frame_setup']['retain_cases']==2400 and p['frame_setup']['exact_whole_memory']
assert p['compositor']['cases']==4800 and p['compositor']['row_preparation_cases']==1800
assert p['compositor']['pair_build_cases']==2400 and p['compositor']['row_range_cases']==2400
assert p['pause_asm']['valid_codec_tables_unchanged'] and p['pause_asm']['codec_states_cannot_enter_code_tails']
assert p['snapshot']['cases']==512
assert p['mixer']['cases']==864 and p['mixer']['hsync_body_cycles']==240
assert p['before']['rom_sha256']==bsha and p['after']['rom_sha256']==sha and p['profile']['rom_sha256']==sha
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
        before_over_20ms=sum(v['cycles']>572727.2 for v in b['evaluations'] if v['compose_span_calls']),
        after_over_20ms=sum(v['cycles']>572727.2 for v in t['evaluations'] if v['compose_span_calls']),
        composed_calls=t['composed_frames'],cached_swaps=t['cached_swap_frames'])
assert set(timings)=={'moving','wound','camera-live','poses'}
profile=p['profile']['tests'][0];assert profile['mode']=='poses' and profile['profile_window']=='timed-call-only'
assert sum(v['cycles'] for v in profile['functions'])==sum(profile['render_cycles'])
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-bounds-build.log').read_text())
assert (int(budget[1]),int(budget[2]))==(61438,3559)
layout=read('data/platform-layout.json');assert layout['reserved']==130928 and layout['free']==144
symbols={v[-1]:int(v[0],16) for line in (R/'default/Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
assert symbols['BarbBuildPairs']==symbols['audio_aux_next']+446
assert symbols['BarbBuildPairs']+66==symbols['audio_aux_next']+512
evidence=R/'build/asm-bounds-evidence';evidence.mkdir(exist_ok=True)
for key in paths.keys()-{'native','network','before','after','profile'}:
    target=evidence/(key+'.json');shutil.copyfile(R/paths[key],target);paths[key]=target.relative_to(R).as_posix()
sources=('platform/main.c','platform/compositor.inc','platform/compositor.s','platform/blade_row.inc',
    'platform/pair_table.s','platform/sfa2/scanout.s','platform/sfa2/mixer/generated/three_luts.inc',
    'tools/build_sfa.py','resources/make-debug-sprites.py','tests/check_startup.py',
    'tests/check_linear_scanout.py','tests/check_actor_preparation.py','tests/check_history_bounds.py',
    'tests/check_frame_setup.py','tools/summarize_history_bounds.py','docs/assembly-linear-history.md')
report=dict(passed=True,published=False,target_20ms_always_achieved=False,target_50hz_achieved=False,
    hardware_tested=False,rom_sha256=sha,baseline_sha256=bsha,flash_bytes=int(budget[1]),flash_free=2,
    static_sram_bytes=int(budget[2]),static_sram_saved=3621-int(budget[2]),stack_watermark=n['stack_watermark'],
    spi=layout,packed_assets_unchanged=True,canonical_gameplay_unchanged=True,scanout_cycle_exact=True,
    old_fighter_bound_bytes=322,old_bound_quantization_pixels=4,timings_composed_render_return=timings,
    validation=paths,profile_top_functions=profile['functions'][:20],
    measurement_note='Matched 48-call traces, cached swaps excluded. Pose mean improves about 7 percent; many changed frames still exceed 20 ms. The wound maximum increases. No sustained 50 Hz drawing claim.',
    source_sha256={path:hashlib.sha256((R/path).read_bytes()).hexdigest() for path in sources})
(R/'build/asm-bounds-summary.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:report[k] for k in ('passed','rom_sha256','flash_bytes','static_sram_bytes','stack_watermark','timings_composed_render_return')},indent=2))
