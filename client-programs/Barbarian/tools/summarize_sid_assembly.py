"""Freeze exact-ROM evidence for the SID synth and control-reader assembly."""
from pathlib import Path
import hashlib,json,re,shutil,zipfile
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
rom=(R/'default/BARBARIA.uze').read_bytes();digest=hashlib.sha256(rom).hexdigest()
old=R/'build/asm-sid-hoist-before';old_sha=sha(old/'BARBARIA.uze')
assert read('build/asm-sid-hoist-before/asm-bank-summary.json')['rom_sha256']==old_sha
assert rom[61952:]==(old/'BARBARIA.uze').read_bytes()[61952:],'Packed assets changed'
for f in ('compositor.s','compositor.inc'):
    assert (R/'platform'/f).read_bytes()==(R/'build/asm-bank-final-artifacts'/f).read_bytes()
for name in ('SidRead','SidRefill'):
    pattern=r'static (?:u8|void) '+name+r'\(void\)\{.*?\n\}'
    current=re.search(pattern,(R/'platform/sid.inc').read_text(),re.S)[0].replace('sizeof sidDisk','64')
    assert re.search(pattern,(old/'sid.inc').read_text(),re.S)[0]==current
assert 'static u8 sidDisk[96];' in (R/'platform/sid.inc').read_text()
with zipfile.ZipFile(R/'build/publication-20261028-build19-final/barbarian-source-build19.zip') as z:
    assert z.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes()
room=re.search(r'Room test evidence: .*?(/build/network-room/[^\s]+)',(R/'build/asm-sid-96-network.log').read_text())[1][1:]
paths=dict(native='build/asm-sid-96-native/results.json',pause='build/pause-native/results.json',
    network=room+'/results.json',kernel='build/sid/kernel-check.json',reader='build/sid/reader-check.json',
    producer='build/audio-refill-asm-check.json',scanout='build/linear-scanout-check.json',
    stream='build/sid/stream-check.json',before='build/asm-sid-matched-before/results.json',
    after='build/asm-sid-96-matched-after/results.json',audio='build/asm-sid-96-audio/results.json',
    staging_before='build/asm-sid-64-pose-counts/results.json',staging_after='build/asm-sid-96-pose-counts/results.json',
    compositor='build/asm-compositor-check.json',actors='build/actor-preparation-check.json',bounds='build/history-bounds-check.json')
p={k:read(v) for k,v in paths.items()}
for key in paths.keys()-{'stream','before','after','audio','staging_before','staging_after'}:
    assert p[key]['passed'] and p[key]['rom_sha256']==digest,key
n=p['native'];assert len(n['avr_gameplay_cases'])==113
assert all(n[k]['passed'] for k in ('menus','scrolling','life_bars','consistent_motion','drag'))
assert n['sid_music']['final_underruns']==0 and n['avr_audio']['sfx_underruns']==[0,0]
assert abs(n['combat_performance']['game_hz']-50)<=0.2 and n['combat_performance']['deadline_misses']==0
assert n['cadence']['video_fields']==120 and n['cadence']['game_updates']==100
assert n['stack_watermark']['untouched_margin']>=128
fx=n['gameplay_effects'];assert fx['passed'] and len(fx['effects'])==24
assert all(e['exact_dac_match'] and e['neutral_tail'] for e in fx['effects'])
assert p['pause']['exact_frame_restored'] and p['pause']['background_and_blood_preserved']
assert p['network']['pause_menu']['passed'] and p['network']['matched_settled_checks']==5
assert p['network']['music_underruns']==[0,0]
assert all(v['untouched_margin']>=128 for v in p['network']['stack_watermark'])
k=p['kernel'];assert k['cases']==10800 and k['samples']==252004 and k['split_cases']==500
assert k['whole_memory_exact'] and k['abi_preserved'] and k['baseline_sha256']==old_sha
assert all(v['after_cycles']<v['before_cycles'] for v in k['groups'].values())
r=p['reader'];assert r['cases']==9744 and r['exact_whole_memory'] and r['exact_spi_bursts']
assert r['all_ring_tails'] and r['all_buffered_positions'] and r['baseline_sha256']==old_sha
assert all(v['after_cycles']<v['before_cycles'] for v in r['groups'].values())
assert p['producer']['exact_memory'] and p['producer']['exact_music_handoff']
assert p['scanout']['cases']==56 and p['scanout']['exact_spi_and_dac_cycles']
s=p['stream'];assert s['passed'] and s['packet_comparisons']==394988 and s['complete_loops']==[2,2,2]
assert s['maximum_disk_burst']==96
assert p['compositor']['cases']==4800 and p['compositor']['row_preparation_cases']==1800
assert p['actors']['cases']==2400 and p['actors']['exact_whole_memory']
assert p['bounds']['row_calls']==38912 and p['bounds']['independent_damage_oracle']
assert p['before']['rom_sha256']==old_sha and p['after']['rom_sha256']==digest
b={t['mode']:t for t in p['before']['tests']};timings={}
for t in p['after']['tests']:
    v=b[t['mode']];assert len(t['evaluations'])==len(v['evaluations'])==48
    assert t['composed_frames']==v['composed_frames'] and t['endpoint']==v['endpoint']=='render-return'
    assert t['audio_underruns']==dict(music=0,effects=[0,0])
    timings[t['mode']]={key:dict(before=v[key],after=t[key]) for key in
        ('average_composed_ms','max_composed_ms','composed_over_20ms','average_evaluation_ms')}
assert set(timings)=={'moving','wound','camera-live','poses'}
captures={}
for label,source in (('before',p['before']),('after',p['after'])):
    t=next(t for t in source['tests'] if t['mode']=='poses');e=next(e for e in t['evaluations'] if e['index']==46)
    assert e['instruction_cycles']==e['cycles']==sum(f['cycles'] for f in e['instruction_functions'])
    captures[label]=e
audio=p['audio'];assert audio['rom_sha256']==digest and audio['loop_sfx']
a=audio['tests'][0];assert a['audio_underruns']==dict(music=0,effects=[0,0])
assert len(a['evaluations'])==12 and a['maximum_audio_service_gap_ms']<12
for e in a['evaluations']:
    for key in ('audio_before','audio_after'):
        active=e[key]['spiram_adpcm_sfx_active'];assert active&255 and active>>8
sb=p['staging_before'];sa=p['staging_after'];assert sa['rom_sha256']==digest
assert sb['rom_sha256']==sha(R/'build/asm-sid-reader-64/BARBARIA.uze')
for v in (sb,sa):
    assert len(v['tests'])==1 and len(v['tests'][0]['evaluations'])==96
    assert v['tests'][0]['audio_underruns']==dict(music=0,effects=[0,0])
assert sb['tests'][0]['function_entry_hits']['disk_readp']==50 and sa['tests'][0]['function_entry_hits']['disk_readp']==38
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-sid-96-build.log').read_text())
assert tuple(map(int,budget.groups()))==(61428,3601)
layout=read('data/platform-layout.json');assert (layout['reserved'],layout['free'])==(130928,144)
compat=hashlib.sha256(b'Barbarian SFA2 video/audio v1\0')
for folder in (R,R/'network',R/'data',R/'platform',R/'platform/sfa2',R/'platform/kernel'):
    for path in sorted(folder.rglob('*') if folder in (R/'platform/sfa2',R/'platform/kernel') else folder.iterdir(),key=lambda p:p.as_posix()):
        if path.is_file() and path.suffix.lower() in ('.c','.h','.inc','.s','.dat'):
            compat.update(path.relative_to(R).as_posix().encode()+b'\0'+path.read_bytes())
assert (R/'default/sfa/network_compat.h').read_text().strip().endswith(','.join(map(str,compat.digest()[:4])))
evidence=R/'build/asm-sid-final-evidence';evidence.mkdir(exist_ok=True)
for key,path in paths.items():shutil.copyfile(R/path,evidence/(key+'.json'))
sources=('platform/sid_pulse.s','platform/sid.inc','tools/build_sfa.py','tools/profile_render.py',
    'tests/check_sid_kernel.py','tests/check_sid_reader.py','tests/check_sid_stream.py',
    'tests/check_network_room.py','tools/summarize_sid_assembly.py',
    'docs/assembly-sid-production.md','README.md')
report=dict(passed=True,rom_sha256=digest,baseline_sha256=old_sha,flash=61428,static_sram=3601,
    spi_reserved=130928,spi_free=144,stack=n['stack_watermark'],online_stack=p['network']['stack_watermark'],timings=timings,
    captured_spike=captures,maximum_two_effect_service_gap_ms=a['maximum_audio_service_gap_ms'],
    all_frames_within_20ms=all(t['max_composed_ms']<=20 for t in p['after']['tests']),published=False,
    proofs={key:'build/asm-sid-final-evidence/'+key+'.json' for key in paths},input_proofs=paths,
    source_sha256={f:sha(R/f) for f in sources})
(R/'build/asm-sid-summary.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({key:value for key,value in report.items() if key!='captured_spike'},indent=2))
