"""Freeze exact-ROM evidence for the SID cold branches and short sample loop."""
from pathlib import Path
import hashlib,json,re,shutil,zipfile
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
digest=sha(R/'default/BARBARIA.uze');old=R/'build/asm-merge-before';old_sha=sha(old/'BARBARIA.uze')
assert old_sha==read('build/asm-margin-summary.json')['rom_sha256']
rom=(R/'default/BARBARIA.uze').read_bytes()
assert rom[61952:]==(old/'BARBARIA.uze').read_bytes()[61952:]
for f in ('compositor.s','compositor.inc'):
    assert (R/'platform'/f).read_bytes()==(old/f).read_bytes(),'Merge experiment was not restored'
with zipfile.ZipFile(R/'build/publication-20261028-build19-final/barbarian-source-build19.zip') as z:
    assert z.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes()
room=re.search(r'Room test evidence: .*?(/build/network-room/[^\s]+)',(R/'build/asm-shortloop-network.log').read_text())[1][1:]
paths=dict(native='build/asm-shortloop-native/results.json',pause='build/pause-native/results.json',
    network=room+'/results.json',kernel='build/sid/kernel-check.json',span_merge='build/span-merge-check.json',
    scanout='build/linear-scanout-check.json',before='build/asm-margin-traffic-after-v2/results.json',
    after='build/asm-shortloop-trace/results.json',audio='build/asm-shortloop-audio/results.json',
    merge10='build/asm-merge-10-trace/results.json',merge18='build/asm-merge-18-trace/results.json')
p={k:read(v) for k,v in paths.items()}
for k in ('native','pause','network','kernel','span_merge','scanout'):
    assert p[k]['passed'] and p[k]['rom_sha256']==digest,k
n=p['native'];assert len(n['avr_gameplay_cases'])==113
assert all(n[k]['passed'] for k in ('menus','scrolling','life_bars','consistent_motion','drag'))
assert n['sid_music']['final_underruns']==0 and n['avr_audio']['sfx_underruns']==[0,0]
assert abs(n['combat_performance']['game_hz']-50)<=0.2 and n['combat_performance']['deadline_misses']==0
assert n['cadence']['video_fields']==120 and n['cadence']['game_updates']==100
assert n['stack_watermark']['untouched_margin']>=128
fx=n['gameplay_effects'];assert fx['passed'] and len(fx['effects'])==24
assert all(e['exact_dac_match'] and e['neutral_tail'] for e in fx['effects'])
assert p['pause']['exact_frame_restored'] and p['pause']['background_and_blood_preserved']
net=p['network'];assert net['pause_menu']['passed'] and net['matched_settled_checks']==5
assert net['music_underruns']==[0,0] and all(v['untouched_margin']>=128 for v in net['stack_watermark'])
k=p['kernel'];assert k['cases']==10800 and k['samples']==252004 and k['split_cases']==500
assert k['baseline_sha256']==old_sha and k['whole_memory_exact'] and k['abi_preserved']
kernel={name:dict(**v,improvement_percent=100*(1-v['after_cycles']/v['before_cycles'])) for name,v in k['groups'].items()}
assert all(kernel['catalog-'+str(i)]['improvement_percent']>0 for i in (1,2,3))
span=p['span_merge'];assert span['merge_gap_bytes']==span['baseline_merge_gap_bytes']==6
assert span['cases']==12000 and span['paint_totals']['current']==span['paint_totals']['baseline']
assert span['previous_assembly_cycles']==span['after_cycles'] and span['baseline_sha256']==old_sha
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
experiment={}
for name in ('merge10','merge18'):
    rows={t['mode']:t for t in p[name]['tests']};assert set(rows)==set(before)
    experiment[name]={m:{key:rows[m][key] for key in
        ('average_composed_ms','max_composed_ms','composed_over_20ms','foreground_spi')} for m in before}
    if name=='merge10':
        assert all(rows[m]['render_cycles']==before[m]['render_cycles'] for m in before)
    else:
        assert rows['wound']['average_composed_ms']>before['wound']['average_composed_ms']
        assert rows['wound']['foreground_spi']['read_bytes']>before['wound']['foreground_spi']['read_bytes']
audio=p['audio'];assert audio['rom_sha256']==digest and audio['loop_sfx']
a=audio['tests'][0];assert len(a['evaluations'])==12 and a['audio_underruns']==dict(music=0,effects=[0,0])
assert a['maximum_audio_service_gap_ms']<12
for e in a['evaluations']:
    for key in ('audio_before','audio_after'):
        active=e[key]['spiram_adpcm_sfx_active'];assert active&255 and active>>8
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-sid-shortloop-build.log').read_text())
assert tuple(map(int,budget.groups()))==(61432,3601)
layout=read('data/platform-layout.json');assert (layout['reserved'],layout['free'])==(130928,144)
compat=hashlib.sha256(b'Barbarian SFA2 video/audio v1\0')
for folder in (R,R/'network',R/'data',R/'platform',R/'platform/sfa2',R/'platform/kernel'):
    for path in sorted(folder.rglob('*') if folder in (R/'platform/sfa2',R/'platform/kernel') else folder.iterdir(),key=lambda p:p.as_posix()):
        if path.is_file() and path.suffix.lower() in ('.c','.h','.inc','.s','.dat'):
            compat.update(path.relative_to(R).as_posix().encode()+b'\0'+path.read_bytes())
assert (R/'default/sfa/network_compat.h').read_text().strip().endswith(','.join(map(str,compat.digest()[:4])))
evidence=R/'build/asm-shortloop-evidence';evidence.mkdir(exist_ok=True)
for key,path in paths.items():shutil.copyfile(R/path,evidence/(key+'.json'))
sources=('platform/sid_pulse.s','tests/check_span_merge.py','tools/summarize_shortloop.py',
    'docs/assembly-short-sid-loop.md','README.md')
report=dict(passed=True,rom_sha256=digest,baseline_sha256=old_sha,flash=61432,static_sram=3601,
    spi_reserved=130928,spi_free=144,stack=n['stack_watermark'],online_stack=net['stack_watermark'],
    kernel=kernel,timings=timings,foreground_spiram=traffic,rejected_merge_experiments=experiment,
    maximum_two_effect_service_gap_ms=a['maximum_audio_service_gap_ms'],
    all_frames_within_20ms=all(t['max_composed_ms']<=20 for t in p['after']['tests']),published=False,
    proofs={key:'build/asm-shortloop-evidence/'+key+'.json' for key in paths},input_proofs=paths,
    source_sha256={f:sha(R/f) for f in sources})
(R/'build/asm-shortloop-summary.json').write_text(json.dumps(report,indent=2)+'\n')
snapshot=R/'build/asm-shortloop-artifacts';snapshot.mkdir(exist_ok=True)
for f in sources:shutil.copyfile(R/f,snapshot/Path(f).name)
for f in ('BARBARIA.uze','Barbarian.elf','Barbarian.sym','Barbarian.lss'):shutil.copyfile(R/'default'/f,snapshot/f)
print(json.dumps(report,indent=2))
