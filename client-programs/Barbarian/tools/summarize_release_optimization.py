"""Freeze verification for the final local optimization/reload-fix ROM."""
from pathlib import Path
import hashlib,json,re,shutil

R=Path(__file__).resolve().parents[1]
OUT=R/'build/release-opt-evidence';OUT.mkdir(exist_ok=True)
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
rom=R/'default/BARBARIN.UZE';sha=digest(rom)
before=R/'build/release-opt-before';baseline_sha=digest(before/'BARBARIN.UZE')
original_art=json.loads((before/'art-manifest.json').read_text())
current_art={str(p.relative_to(R)):digest(p) for p in (R/'resources').rglob('*.png')}
assert original_art==current_art,'Source artwork changed during the pass'
assert rom.read_bytes()[61952:]==(before/'BARBARIN.UZE').read_bytes()[61952:],'Appended assets changed'
build=json.loads((R/'default/sfa/build.json').read_text())
assert build['sha256']==sha and build['test_shortcut'] is False
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096 static SRAM',(R/'build/release-opt-build.log').read_text())
assert budget

paths={
 'actors':'build/actor-preparation-check.json',
 'compositor':'build/asm-compositor-check.json',
 'audio_fifo':'build/audio-refill-asm-check.json',
 'sid_producer':'build/asm-sid-refill-check.json',
 'sid_reader':'build/sid/reader-check.json',
 'graphics_bursts':'build/asm-graphics-check.json',
 'foreground_spi':'build/spi-17-foreground-audit.json',
 'scanout_spi':'build/spi-17-scanout-audit.json',
 'sync_slots':'build/sync-slot-checks.json',
 'resident_assets':'build/render50-resident-assets/results.json',
 'input_bell':'build/release-audit-20261029/audio-controls.json',
 'offline_pause':'build/pause-native/results.json',
 'scene_resume':'build/release-opt-scene/results.json',
 'native_sync':'build/release-opt-sync-final/results.json',
 'native_gameplay':'build/release-opt-native-final/results.json',
 'native_profiles':'build/release-opt-profile-final/results.json',
}
network=[]
for p in sorted((R/'build/network-room').glob('*/results.json')):
    j=json.loads(p.read_text())
    if j.get('passed') and j.get('rom_sha256')==sha:network.append(p)
assert network,'Missing current-ROM online evidence'
paths['online']=str(network[-1].relative_to(R))
reports={};evidence={}
for name,relative in paths.items():
    path=R/relative;report=json.loads(path.read_text())
    assert report['rom_sha256']==sha,(name,'Wrong ROM')
    assert report.get('passed',True),(name,'Failed')
    dest=OUT/(name+'.json');shutil.copy2(path,dest)
    reports[name]=report
    evidence[name]={'source':relative,'frozen':str(dest.relative_to(R)),'sha256':digest(dest)}

scene=reports['scene_resume'];assert len(scene['cases'])==8
assert scene['all_resumes_in_vsync'] and scene['all_first_lines_correct'] and scene['all_periods_clean']
native=reports['native_gameplay'];assert len(native['avr_gameplay_cases'])==113
assert len(native['gameplay_effects']['effects'])==24
assert native['stack_watermark']['untouched_margin']>=128
assert native['sid_music']['final_underruns']==0
for capture in reports['native_sync']['captures']:
    assert not capture['unusual'] and set(map(int,capture['periods']))<={910,1820}
    assert set(map(int,capture['low_widths']))<={68,136,774}
assert reports['scanout_spi']['minimum_out_to_out_clocks']>=18
assert reports['scanout_spi']['minimum_out_to_in_clocks']>=17
online=reports['online'];assert online['matched_settled_checks']>=3
assert online['pause_menu']['passed'] and all(row['passed'] for row in online['sync'])
assert online['music_underruns']==[0,0]

profiles=reports['native_profiles'];assert profiles['loop_sfx']
assert len(profiles['tests'])==4
baseline_profiles=json.loads((R/'build/release-opt-baseline/results.json').read_text())
assert baseline_profiles['rom_sha256']==baseline_sha
timing=[]
for old,new in zip(baseline_profiles['tests'],profiles['tests']):
    assert old['mode']==new['mode'] and old['composed_frames']==new['composed_frames']
    assert new['audio_underruns']=={'music':0,'effects':[0,0]}
    keys=('average_composed_ms','max_composed_ms','composed_frames','cached_swap_frames','composed_over_20ms')
    timing.append({'mode':new['mode'],'before':{k:old[k] for k in keys},'after':{k:new[k] for k in keys}})
for n in ('BARBARIN.UZE','Barbarian.elf','Barbarian.sym','Barbarian.lss'):
    shutil.copy2(R/'default'/n,OUT/n)
summary={'passed':True,'rom_sha256':sha,'baseline_sha256':baseline_sha,
 'source_pngs_unchanged':len(current_art),'appended_assets_identical':True,
 'resources':{'flash':int(budget[1]),'flash_limit':61440,'static_sram':int(budget[2]),'sram':4096,'reserved_spi':130986,'spi':131072},
 'actor_setup':{k:reports['actors'][k] for k in ('cases','cpu_cycles','baseline_cpu_cycles','slower_cases')},
 'span_cpu':reports['compositor']['span_kernel_cycles'],'span_cycles_saved_per_call':7,
 'native_stack':native['stack_watermark'],'online_stack':online['stack_watermark'],
 'frame_timings':timing,'constant_20ms_achieved':False,'physical_hardware_tested':False,
 'evidence':evidence}
(R/'build/release-opt-summary.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps({k:v for k,v in summary.items() if k not in ('evidence','frame_timings')},indent=2))
