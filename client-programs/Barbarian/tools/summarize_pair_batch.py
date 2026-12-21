"""Collect exact-ROM aligned pair-kernel and four-row audio-service evidence."""
from pathlib import Path
import hashlib,json,re,shutil,zipfile
R=Path(__file__).resolve().parents[1]
def read(path):return json.loads((R/path).read_text(encoding='utf-8'))
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
baseline=(R/'build/asm-span-batch-before/BARBARIA.uze').read_bytes();bsha=hashlib.sha256(baseline).hexdigest()
assert read('build/asm-span-batch-before/summary.json')['rom_sha256']==bsha
assert baseline[61952:]==rom[61952:],'Packed assets changed'
with zipfile.ZipFile(R/'build/publication-20261028-build19-final/barbarian-source-build19.zip') as z:
    assert z.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes()
compat=hashlib.sha256(b'Barbarian SFA2 video/audio v1\0')
for folder in (R,R/'network',R/'data',R/'platform',R/'platform/sfa2',R/'platform/kernel'):
    for path in sorted(folder.rglob('*') if folder in (R/'platform/sfa2',R/'platform/kernel') else folder.iterdir(),key=lambda p:p.as_posix()):
        if path.is_file() and path.suffix.lower() in ('.c','.h','.inc','.s','.dat'):
            compat.update(path.relative_to(R).as_posix().encode()+b'\0'+path.read_bytes())
assert (R/'default/sfa/network_compat.h').read_text().strip().endswith(','.join(map(str,compat.digest()[:4])))
room=re.search(r'Room test evidence: .*?(/build/network-room/[^\s]+)',(R/'build/asm-batch-network.log').read_text())[1][1:]
paths=dict(native='build/asm-batch-native/results.json',pause='build/pause-native/results.json',
    scanout='build/linear-scanout-check.json',actors='build/actor-preparation-check.json',
    bounds='build/history-bounds-check.json',frame_setup='build/frame-setup-check.json',
    compositor='build/asm-compositor-check.json',random='build/blit-pairs-check.json',
    real='build/real-pose-blends-check.json',pause_asm='build/pause-asm-check.json',
    snapshot='build/pause-snapshot-check.json',mixer='build/audio-check/three-mixer-checks.json',
    network=room+'/results.json',host='build/scaling-check/results.json',
    before='build/asm-batch-matched-before/results.json',after='build/asm-batch-matched-after/results.json',
    service_gaps='build/asm-batch-service-gaps-v2/results.json',effect_gaps='build/asm-batch-two-sfx-gaps-v2/results.json')
p={key:read(path) for key,path in paths.items()}
for key in paths.keys()-{'before','after','service_gaps','effect_gaps','host'}:
    assert p[key]['passed'] and p[key]['rom_sha256']==sha,key
n=p['native'];assert len(n['avr_gameplay_cases'])==113
assert n['menus']['passed'] and n['scrolling']['passed'] and n['life_bars']['passed']
assert n['consistent_motion']['passed'] and n['drag']['maximum_pixel_jump']<=1
assert n['stack_watermark']['untouched_margin']>=128
assert n['sid_music']['final_underruns']==0 and n['avr_audio']['sfx_underruns']==[0,0]
assert n['combat_performance']['deadline_misses']==0 and n['combat_performance']['game_hz']==50
effects=n['gameplay_effects'];assert effects['passed'] and len(effects['effects'])==24
assert all(e['exact_dac_match'] and e['neutral_tail'] for e in effects['effects'])
assert sum(e['decoded_samples'] for e in effects['effects'])==202436
assert p['pause']['exact_frame_restored'] and p['pause']['background_and_blood_preserved']
assert p['network']['pause_menu']['passed'] and p['network']['music_underruns']==[0,0]
assert p['network']['matched_settled_checks']==5
assert p['scanout']['cases']==56 and p['scanout']['exact_spi_and_dac_cycles']
assert p['actors']['cases']==2400 and p['actors']['exact_whole_memory']
assert p['bounds']['row_calls']==38912 and p['bounds']['independent_damage_oracle']
assert p['frame_setup']['retain_cases']==2400 and p['frame_setup']['exact_whole_memory']
c=p['compositor'];assert c['cases']==4800 and c['row_preparation_cases']==1800
assert c['all_bound_validity_masks'] and c['cached_bound_repairs']==206
assert c['row_exact_baseline_pixels_and_damage'] and c['row_cursors_equivalent']
assert c['row_kernel_cycles']['all']['before_cycles']==c['row_kernel_cycles']['all']['after_cycles']
assert p['pause_asm']['valid_codec_tables_unchanged'] and p['pause_asm']['codec_states_cannot_enter_code_tails']
assert p['snapshot']['cases']==512 and p['mixer']['cases']==864 and p['mixer']['hsync_body_cycles']==240
real=p['real'];assert real['cases']==24926 and real['pairs']==139672 and real['baseline_sha256']==bsha
assert real['whole_memory_exact'] and real['independent_pixel_oracle'] and real['palette_alignment']==32
assert real['private_y_cursor'] and real['saved_register_bytes']==0 and real['after_cycles']<real['before_cycles']
random=p['random'];assert random['cases']==2000 and random['pixel_pairs']==24936 and random['private_y_cursor']
host=p['host'];assert host['passed'] and host['cases']==16416 and host['wound_history_cases']==8640
assert host['rows_per_audio_check']==4 and host['blood_only_audio_refills']==24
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
        before_over_20ms=b['composed_over_20ms'],after_over_20ms=t['composed_over_20ms'],
        composed_calls=t['composed_frames'],cached_swaps=t['cached_swap_frames'])
    assert t['average_composed_ms']<b['average_composed_ms'] and t['max_composed_ms']<b['max_composed_ms']
assert set(timings)=={'moving','wound','camera-live','poses'}
gaps={}
for key in ('service_gaps','effect_gaps'):
    assert p[key]['rom_sha256']==sha
    for t in p[key]['tests']:
        assert t['endpoint']=='render-return' and t['maximum_audio_service_gap_ms']<12
        assert t['audio_underruns']==dict(music=0,effects=[0,0])
        assert len(t['evaluations'])==12
        assert all(v['audio_service_offsets_cycles'] for v in t['evaluations'] if v['compose_span_calls'])
        gaps[(key+'/' if key=='effect_gaps' else '')+t['mode']]=t['maximum_audio_service_gap_ms']
assert {t['mode'] for t in p['service_gaps']['tests']}=={'poses','wound','bloody','decap'}
assert p['effect_gaps']['loop_sfx'] and len(p['effect_gaps']['tests'])==1
for e in p['effect_gaps']['tests'][0]['evaluations']:
    for point in ('audio_before','audio_after'):
        active=e[point]['spiram_adpcm_sfx_active'];assert active&255 and active>>8
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-audio-batch-build.log').read_text())
assert (int(budget[1]),int(budget[2]))==(61436,3569)
layout=read('data/platform-layout.json');assert layout['reserved']==130928 and layout['free']==144
symbols={v[-1]:int(v[0],16) for line in (R/'default/Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
assert not symbols['barbAsmComposePairs']&31 and 'BarbBlendPairsRaw' in symbols and 'BarbBlendPairs' not in symbols
assert (R/'platform/compositor.s').read_text()==(R/'build/asm-pair-raw-before-flags/compositor.s').read_text(), 'Rejected row-flag experiment retained'
evidence=R/'build/asm-batch-evidence';evidence.mkdir(exist_ok=True)
for key in paths.keys()-{'native','network','before','after','service_gaps','effect_gaps'}:
    target=evidence/(key+'.json');shutil.copyfile(R/paths[key],target);paths[key]=target.relative_to(R).as_posix()
sources=('platform/compositor.inc','platform/compositor.s','platform/blit_pairs.s','tools/build_sfa.py',
    'tools/profile_render.py','tests/check_blit_pairs.py','tests/check_real_pose_blends.py',
    'tests/check_asm_compositor.py','tests/check_scaling.py','docs/assembly-pair-batching.md','tools/summarize_pair_batch.py')
report=dict(passed=True,published=False,target_20ms_always_achieved=False,target_50hz_achieved=False,
    hardware_tested=False,rom_sha256=sha,baseline_sha256=bsha,flash_bytes=61436,flash_free=4,
    static_sram_bytes=3569,stack_watermark=n['stack_watermark'],spi=layout,
    packed_assets_unchanged=True,canonical_gameplay_unchanged=True,palette_alignment=32,rows_per_audio_check=4,
    real_pair_cycle_reduction_percent=100*(1-real['after_cycles']/real['before_cycles']),
    maximum_audio_service_gaps_ms=gaps,timings_composed_render_return=timings,validation=paths,
    measurement_note='All four matched means and maxima improve. Movement mean is below 20 ms; individual calls and pose changes still exceed it. Audio-gap traces are separate stepped measurements, including both real effect lanes looping, with zero underruns.',
    source_sha256={path:hashlib.sha256((R/path).read_bytes()).hexdigest() for path in sources})
(R/'build/asm-batch-summary.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:report[k] for k in ('passed','rom_sha256','flash_bytes','static_sram_bytes','stack_watermark','maximum_audio_service_gaps_ms','timings_composed_render_return')},indent=2))
