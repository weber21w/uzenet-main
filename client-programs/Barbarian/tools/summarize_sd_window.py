"""Freeze exact-ROM evidence for the buffered SD admission window."""
from pathlib import Path
import hashlib,json,re,shutil,zipfile
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
digest=sha(R/'default/BARBARIA.uze');old=R/'build/sd-window-before';old_sha=sha(old/'BARBARIA.uze')
prior=read('build/sd-window-before/asm-palette-summary.json');assert prior['rom_sha256']==old_sha
for f in ('platform/compositor.s','platform/blit_pairs.s','tools/build_sfa.py'):
    assert sha(R/f)==prior['source_sha256'][f],f
assert (R/'platform/graphics_bus.s').read_bytes()==(old/'graphics_bus.s').read_bytes()
assert sha(R/'platform/sid_pulse.s')==read('build/asm-shortloop-summary.json')['source_sha256']['platform/sid_pulse.s']
assert (R/'default/BARBARIA.uze').read_bytes()[61952:]==(old/'BARBARIA.uze').read_bytes()[61952:]
with zipfile.ZipFile(R/'build/publication-20261028-build19-final/barbarian-source-build19.zip') as z:
    assert z.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes()
driver=(R/'default/sfa/diskio.c').read_text()
assert 'AudioBusWait(buffer?768:2048)' in driver and 'attempt<8' in driver
assert 'sync_pulse>=61&&sync_pulse<=197' in driver
room=re.search(r'Room test evidence: .*?(/build/network-room/[^\s]+)',(R/'build/sd-window-network.log').read_text())[1][1:]
paths=dict(native='build/sd-window-native/results.json',pause='build/pause-native/results.json',
    network=room+'/results.json',model='build/sd-window-check.json',scanout='build/linear-scanout-check.json',
    before='build/asm-palette-trace/results.json',after='build/sd-window-trace/results.json',
    probe_before='build/sd-window-probe-before/results.json',probe_after='build/sd-window-probe-after/results.json',
    audio='build/sd-window-audio/results.json')
p={k:read(v) for k,v in paths.items()}
for k in ('native','pause','network','model','scanout','probe_after'):
    assert p[k]['passed'] and p[k]['rom_sha256']==digest,k
assert p['probe_before']['passed'] and p['probe_before']['rom_sha256']==old_sha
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
m=p['model'];assert m['cases']==228 and m['admission_cases']==100
assert m['baseline_sha256']==old_sha and m['exact_payload'] and m['no_raster_collisions']
assert m['full_sector_drain'] and m['abi_preserved'] and m['null_forwarding_guard_unchanged']
probes={}
for key,guard in (('probe_before',2048),('probe_after',768)):
    rows={c['pulse']:c for c in p[key]['cases']};assert set(rows)=={208,219,199,198,55,252}
    assert all(c['guard_bytes']==guard and c['exact_file_bytes'] and not c['raster_misses'] for c in rows.values())
    probes[key]=rows
for pulse in (208,199):
    assert probes['probe_before'][pulse]['guard_wait_ms']>8 and probes['probe_after'][pulse]['guard_wait_ms']<0.01
assert abs(probes['probe_before'][198]['guard_wait_ms']-probes['probe_after'][198]['guard_wait_ms'])<0.1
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
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/sd-window-final-build.log').read_text())
assert tuple(map(int,budget.groups()))==(61440,3601)
layout=read('data/platform-layout.json');assert (layout['reserved'],layout['free'])==(130928,144)
evidence=R/'build/sd-window-evidence';evidence.mkdir(exist_ok=True)
for key,path in paths.items():shutil.copyfile(R/path,evidence/(key+'.json'))
sources=('platform/sfa2/stream_diskio.py','tests/check_sd_window.py','tools/profile_sd_window.py',
    'tools/summarize_sd_window.py','docs/sd-read-window.md','README.md')
report=dict(passed=True,rom_sha256=digest,baseline_sha256=old_sha,flash=61440,static_sram=3601,
    spi_reserved=130928,spi_free=144,stack=n['stack_watermark'],online_stack=net['stack_watermark'],
    buffered_guard_bytes=768,null_guard_bytes=2048,token_cutoff_unchanged=True,
    controlled_guards=probes,model_metrics=m['metrics'],timings=timings,foreground_spiram=traffic,
    maximum_two_effect_service_gap_ms=a['maximum_audio_service_gap_ms'],
    all_frames_within_20ms=all(t['max_composed_ms']<=20 for t in p['after']['tests']),adopted=True,published=False,
    proofs={key:'build/sd-window-evidence/'+key+'.json' for key in paths},input_proofs=paths,
    source_sha256={f:sha(R/f) for f in sources})
(R/'build/sd-window-summary.json').write_text(json.dumps(report,indent=2)+'\n')
snapshot=R/'build/sd-window-artifacts';snapshot.mkdir(exist_ok=True)
for f in sources:shutil.copyfile(R/f,snapshot/Path(f).name)
for f in ('BARBARIA.uze','Barbarian.elf','Barbarian.sym','Barbarian.lss'):shutil.copyfile(R/'default'/f,snapshot/f)
shutil.copyfile(R/'default/sfa/diskio.c',snapshot/'diskio.c')
print(json.dumps(report,indent=2))
