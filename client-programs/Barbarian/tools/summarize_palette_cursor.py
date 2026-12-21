"""Freeze exact-ROM evidence for the one-page palette cursor optimization."""
from pathlib import Path
import hashlib,json,re,shutil,zipfile
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
digest=sha(R/'default/BARBARIA.uze');old=R/'build/asm-palette-before';old_sha=sha(old/'BARBARIA.uze')
prior=read('build/asm-palette-before/asm-shortloop-summary.json');assert old_sha==prior['rom_sha256']
assert sha(R/'platform/sid_pulse.s')==prior['source_sha256']['platform/sid_pulse.s']
assert (R/'platform/compositor.inc').read_bytes()==(old/'compositor.inc').read_bytes()
assert (R/'default/BARBARIA.uze').read_bytes()[61952:]==(old/'BARBARIA.uze').read_bytes()[61952:]
with zipfile.ZipFile(R/'build/publication-20261028-build19-final/barbarian-source-build19.zip') as z:
    assert z.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes()
room=re.search(r'Room test evidence: .*?(/build/network-room/[^\s]+)',(R/'build/asm-palette-network.log').read_text())[1][1:]
paths=dict(native='build/asm-palette-native/results.json',pause='build/pause-native/results.json',
    network=room+'/results.json',compositor='build/asm-compositor-check.json',
    real_pairs='build/real-pose-blends-check.json',random_pairs='build/blit-pairs-check.json',
    scanout='build/linear-scanout-check.json',before='build/asm-shortloop-trace/results.json',
    after='build/asm-palette-trace/results.json',audio='build/asm-palette-audio/results.json')
p={k:read(v) for k,v in paths.items()}
for k in paths.keys()-{'before','after','audio'}:
    assert p[k]['passed'] and p[k]['rom_sha256']==digest,k
n=p['native'];assert len(n['avr_gameplay_cases'])==113
assert all(n[k]['passed'] for k in ('menus','scrolling','life_bars','consistent_motion','drag'))
assert n['sid_music']['final_underruns']==0 and n['avr_audio']['sfx_underruns']==[0,0]
assert abs(n['combat_performance']['game_hz']-50)<=0.2 and n['combat_performance']['deadline_misses']==0
assert n['cadence']['video_fields']==120 and abs(n['cadence']['game_updates']-100)<=n['cadence']['boundary_tick_tolerance']
assert n['stack_watermark']['untouched_margin']>=128
fx=n['gameplay_effects'];assert fx['passed'] and len(fx['effects'])==24
assert all(e['exact_dac_match'] and e['neutral_tail'] for e in fx['effects'])
assert p['pause']['exact_frame_restored'] and p['pause']['background_and_blood_preserved']
net=p['network'];assert net['pause_menu']['passed'] and net['matched_settled_checks']==5
assert net['music_underruns']==[0,0] and all(v['untouched_margin']>=128 for v in net['stack_watermark'])
c=p['compositor'];assert c['cases']==4800 and c['row_preparation_cases']==1800
assert c['baseline_sha256']==old_sha and c['span_exact_baseline_memory'] and c['span_exact_baseline_transactions']
assert c['row_exact_baseline_pixels_and_damage'] and c['row_exact_baseline_descriptors_and_cursors']
assert c['row_kernel_cycles']['all']['before_cycles']==c['row_kernel_cycles']['all']['after_cycles']
span=c['span_kernel_cycles'];assert span['cases']==4800 and span['after_cycles']<span['before_cycles']
real=p['real_pairs'];assert real['cases']==24926 and real['pairs']==139672 and real['poses']==76
assert real['whole_memory_exact'] and real['ignored_table_high_argument'] and real['baseline_sha256']==old_sha
assert real['before_cycles']-real['after_cycles']==2*real['cases']
random=p['random_pairs'];assert random['cases']==2000 and random['ignored_table_high_argument']
assert random['fixed_palette_page']==real['fixed_palette_page'] and random['baseline_sha256']==old_sha
assert all(v['before']-v['after']==2*v['cases'] for v in random['phase_cycles'].values())
assert p['scanout']['cases']==56 and p['scanout']['exact_spi_and_dac_cycles']
before={t['mode']:t for t in p['before']['tests']};timings={};traffic={}
assert p['before']['rom_sha256']==old_sha and p['after']['rom_sha256']==digest
for t in p['after']['tests']:
    v=before[t['mode']];assert len(t['evaluations'])==len(v['evaluations'])==48
    assert t['endpoint']==v['endpoint']=='render-return' and t['composed_frames']==v['composed_frames']
    assert t['audio_underruns']==v['audio_underruns']==dict(music=0,effects=[0,0])
    assert sum(e['compose_span_calls'] for e in t['evaluations'])==sum(e['compose_span_calls'] for e in v['evaluations'])
    timings[t['mode']]={key:dict(before=v[key],after=t[key]) for key in
        ('average_composed_ms','max_composed_ms','composed_over_20ms','average_evaluation_ms')}
    traffic[t['mode']]=dict(before=v['foreground_spi'],after=t['foreground_spi'])
assert set(timings)=={'moving','wound','camera-live','poses'}
audio=p['audio'];assert audio['rom_sha256']==digest and audio['loop_sfx']
a=audio['tests'][0];assert len(a['evaluations'])==12 and a['audio_underruns']==dict(music=0,effects=[0,0])
assert a['maximum_audio_service_gap_ms']<12
for e in a['evaluations']:
    for key in ('audio_before','audio_after'):
        active=e[key]['spiram_adpcm_sfx_active'];assert active&255 and active>>8
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-palette-build-final.log').read_text())
assert tuple(map(int,budget.groups()))==(61416,3601)
layout=read('data/platform-layout.json');assert (layout['reserved'],layout['free'])==(130928,144)
symbols={v[-1]:int(v[0],16) for l in (R/'default/Barbarian.sym').read_text().splitlines() if len(v:=l.split())==3}
base=symbols['barbAsmComposePairs']&65535;assert not base&31 and (base&255)+128<=256
assert base>>8==real['fixed_palette_page']
compat=hashlib.sha256(b'Barbarian SFA2 video/audio v1\0')
for folder in (R,R/'network',R/'data',R/'platform',R/'platform/sfa2',R/'platform/kernel'):
    for path in sorted(folder.rglob('*') if folder in (R/'platform/sfa2',R/'platform/kernel') else folder.iterdir(),key=lambda p:p.as_posix()):
        if path.is_file() and path.suffix.lower() in ('.c','.h','.inc','.s','.dat'):
            compat.update(path.relative_to(R).as_posix().encode()+b'\0'+path.read_bytes())
assert (R/'default/sfa/network_compat.h').read_text().strip().endswith(','.join(map(str,compat.digest()[:4])))
evidence=R/'build/asm-palette-evidence';evidence.mkdir(exist_ok=True)
for key,path in paths.items():shutil.copyfile(R/path,evidence/(key+'.json'))
sources=('platform/compositor.s','platform/blit_pairs.s','tools/build_sfa.py',
    'tests/check_asm_compositor.py','tests/check_blit_pairs.py','tests/check_real_pose_blends.py',
    'tools/summarize_palette_cursor.py','docs/assembly-palette-cursor.md','README.md')
report=dict(passed=True,rom_sha256=digest,baseline_sha256=old_sha,flash=61416,static_sram=3601,
    spi_reserved=130928,spi_free=144,stack=n['stack_watermark'],online_stack=net['stack_watermark'],
    span_kernel=span,span_kernel_improvement_percent=100*(1-span['after_cycles']/span['before_cycles']),
    pair_kernel_cycles=dict(cases=real['cases'],before=real['before_cycles'],after=real['after_cycles']),
    palette_address=base,palette_page=base>>8,timings=timings,foreground_spiram=traffic,
    maximum_two_effect_service_gap_ms=a['maximum_audio_service_gap_ms'],
    all_frames_within_20ms=all(t['max_composed_ms']<=20 for t in p['after']['tests']),published=False,
    proofs={key:'build/asm-palette-evidence/'+key+'.json' for key in paths},input_proofs=paths,
    source_sha256={f:sha(R/f) for f in sources})
(R/'build/asm-palette-summary.json').write_text(json.dumps(report,indent=2)+'\n')
snapshot=R/'build/asm-palette-artifacts';snapshot.mkdir(exist_ok=True)
for f in sources:shutil.copyfile(R/f,snapshot/Path(f).name)
for f in ('BARBARIA.uze','Barbarian.elf','Barbarian.sym','Barbarian.lss'):shutil.copyfile(R/'default'/f,snapshot/f)
print(json.dumps(report,indent=2))
