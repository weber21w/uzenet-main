"""Freeze exact-ROM evidence for cached history banks and span register work."""
from pathlib import Path
import hashlib,json,re,shutil,zipfile
R=Path(__file__).resolve().parents[1]
def read(path):return json.loads((R/path).read_text())
def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
old=R/'build/asm-span-leaf-before';bsha=digest(old/'BARBARIA.uze')
assert read('build/asm-span-leaf-before/asm-batch-summary.json')['rom_sha256']==bsha
assert rom[61952:]==(old/'BARBARIA.uze').read_bytes()[61952:]
with zipfile.ZipFile(R/'build/publication-20261028-build19-final/barbarian-source-build19.zip') as z:
    assert z.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes()
room=re.search(r'Room test evidence: .*?(/build/network-room/[^\s]+)',(R/'build/asm-bank-final-network.log').read_text())[1][1:]
paths=dict(native='build/asm-bank-final-native/results.json',pause='build/pause-native/results.json',
    network=room+'/results.json',compositor='build/asm-compositor-check.json',
    actors='build/actor-preparation-check.json',bounds='build/history-bounds-check.json',
    spans='build/span-merge-check.json',frame='build/frame-setup-check.json',
    scanout='build/linear-scanout-check.json',host='build/scaling-check/results.json',
    before='build/asm-bank-matched-before/results.json',after='build/asm-bank-final-after/results.json',
    audio='build/asm-bank-final-audio/results.json')
p={k:read(path) for k,path in paths.items()}
for k in paths.keys()-{'host','before','after','audio'}:
    assert p[k]['passed'] and p[k]['rom_sha256']==sha,k
n=p['native'];assert len(n['avr_gameplay_cases'])==113
assert all(n[k]['passed'] for k in ('menus','scrolling','life_bars','consistent_motion'))
assert n['sid_music']['final_underruns']==0 and n['avr_audio']['sfx_underruns']==[0,0]
assert n['stack_watermark']['untouched_margin']>=128
assert n['combat_performance']['deadline_misses']==0 and n['combat_performance']['game_hz']==50
effects=n['gameplay_effects'];assert len(effects['effects'])==24 and effects['passed']
assert all(e['exact_dac_match'] and e['neutral_tail'] for e in effects['effects'])
assert p['pause']['exact_frame_restored'] and p['pause']['background_and_blood_preserved']
assert p['network']['matched_settled_checks']==5 and p['network']['pause_menu']['passed']
assert p['network']['music_underruns']==[0,0]
c=p['compositor'];assert c['cases']==4800 and c['row_preparation_cases']==1800
assert c['cached_bound_repairs']==206 and c['all_bound_validity_masks']
assert c['row_exact_baseline_pixels_and_damage'] and c['row_cursors_equivalent']
assert c['row_kernel_cycles']['all']['after_cycles']<c['row_kernel_cycles']['all']['before_cycles']
assert p['actors']['cases']==2400 and p['actors']['exact_whole_memory']
assert p['bounds']['row_calls']==38912 and p['bounds']['independent_damage_oracle']
assert p['spans']['cases']==12000 and p['spans']['exact_sorted_arrays']
assert p['spans']['after_cycles']<p['spans']['previous_assembly_cycles']
assert p['scanout']['cases']==56 and p['scanout']['exact_spi_and_dac_cycles']
assert p['host']['passed'] and p['host']['wound_history_cases']==8640
assert p['before']['rom_sha256']==bsha and p['after']['rom_sha256']==sha
before={t['mode']:t for t in p['before']['tests']};timings={}
for t in p['after']['tests']:
    b=before[t['mode']]
    assert len(t['evaluations'])==len(b['evaluations'])==48
    assert t['composed_frames']==b['composed_frames']
    assert t['endpoint']==b['endpoint']=='render-return'
    assert t['audio_underruns']==dict(music=0,effects=[0,0])
    timings[t['mode']]={k:dict(before=b[k],after=t[k]) for k in
        ('average_composed_ms','max_composed_ms','composed_over_20ms','average_evaluation_ms','average_cached_swap_ms')}
assert set(timings)=={'moving','wound','camera-live','poses'}
assert p['audio']['rom_sha256']==sha and p['audio']['loop_sfx']
a=p['audio']['tests'][0];assert len(a['evaluations'])==12
assert a['maximum_audio_service_gap_ms']<12 and a['audio_underruns']==dict(music=0,effects=[0,0])
for e in a['evaluations']:
    for point in ('audio_before','audio_after'):
        active=e[point]['spiram_adpcm_sfx_active'];assert active&255 and active>>8
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-bank-span-build.log').read_text())
assert tuple(map(int,budget.groups()))==(61436,3569)
layout=read('data/platform-layout.json');assert (layout['reserved'],layout['free'])==(130928,144)
compat=hashlib.sha256(b'Barbarian SFA2 video/audio v1\0')
for folder in (R,R/'network',R/'data',R/'platform',R/'platform/sfa2',R/'platform/kernel'):
    for path in sorted(folder.rglob('*') if folder in (R/'platform/sfa2',R/'platform/kernel') else folder.iterdir(),key=lambda p:p.as_posix()):
        if path.is_file() and path.suffix.lower() in ('.c','.h','.inc','.s','.dat'):
            compat.update(path.relative_to(R).as_posix().encode()+b'\0'+path.read_bytes())
assert (R/'default/sfa/network_compat.h').read_text().strip().endswith(','.join(map(str,compat.digest()[:4])))
evidence=R/'build/asm-bank-final-evidence';evidence.mkdir(exist_ok=True)
for key,path in paths.items():shutil.copyfile(R/path,evidence/(key+'.json'))
sources=('platform/compositor.s','platform/compositor.inc','tests/check_actor_preparation.py',
    'tests/check_asm_compositor.py','tests/check_history_bounds.py','tests/check_span_merge.py',
    'tests/check_linear_scanout.py','tools/profile_render.py','tools/summarize_bound_banks.py',
    'docs/assembly-history-banks.md','README.md')
report=dict(passed=True,rom_sha256=sha,baseline_sha256=bsha,flash=61436,static_sram=3569,
    spi_reserved=130928,spi_free=144,stack=n['stack_watermark'],timings=timings,
    maximum_two_effect_service_gap_ms=a['maximum_audio_service_gap_ms'],
    all_frames_within_20ms=all(t['max_composed_ms']<=20 for t in p['after']['tests']),published=False,
    proofs={key:'build/asm-bank-final-evidence/'+key+'.json' for key in paths},input_proofs=paths,
    source_sha256={s:digest(R/s) for s in sources})
(R/'build/asm-bank-summary.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
