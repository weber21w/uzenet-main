"""Freeze exact-ROM evidence for the complete assembly SID foreground producer."""
from pathlib import Path
import hashlib,json,re,shutil,zipfile
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
old=R/'build/asm-sid-refill-before';digest=sha(R/'default/BARBARIA.uze');old_sha=sha(old/'BARBARIA.uze')
assert old_sha==read('build/sd-window-summary.json')['rom_sha256']
assert (old/'sid_pulse.s').read_bytes()==(R/'platform/sid_pulse.s').read_bytes()
assert (R/'default/BARBARIA.uze').read_bytes()[61952:]==(old/'BARBARIA.uze').read_bytes()[61952:]
with zipfile.ZipFile(R/'build/publication-20261028-build19-final/barbarian-source-build19.zip') as z:
 assert z.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes()
room=re.search(r'Room test evidence: .*?(/build/network-room/[^\s]+)',(R/'build/asm-sid-refill-network.log').read_text())[1][1:]
paths=dict(native='build/asm-sid-refill-native/results.json',pause='build/pause-native/results.json',
 network=room+'/results.json',model='build/asm-sid-refill-check.json',scanout='build/linear-scanout-check.json',
 before='build/sd-window-trace/results.json',after='build/asm-sid-refill-trace/results.json',
 audio='build/asm-sid-refill-audio/results.json',host_stream='build/sid/stream-check.json')
p={k:read(v) for k,v in paths.items()}
for k in ('native','pause','network','model','scanout'):
 assert p[k]['passed'] and p[k]['rom_sha256']==digest,k
assert p['model']['baseline_sha256']==p['scanout']['baseline_sha256']==old_sha
m=p['model'];assert m['cases']==1744 and m['real_synth_cases']==80 and m['nested_service_calls']==35
assert m['slower_cases']==0 and m['abi_preserved'] and m['exact_state'] and m['exact_pcm']
assert m['exact_whole_application_memory'] and m['exact_spi_and_call_order']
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
assert p['scanout']['cases']==56 and p['scanout']['exact_spi_and_dac_cycles']
host=p['host_stream'];assert host['passed'] and host['packet_comparisons']==394988 and host['complete_loops']==[2,2,2]
assert host['maximum_disk_burst']==96 and host['fat_callback_reentry'] and host['simulated_sd_outage_ms']==100
before={t['mode']:t for t in p['before']['tests']};timings={}
assert p['before']['rom_sha256']==old_sha and p['after']['rom_sha256']==digest
for t in p['after']['tests']:
 v=before[t['mode']];assert len(t['evaluations'])==len(v['evaluations'])==48
 assert t['endpoint']==v['endpoint']=='render-return' and t['composed_frames']==v['composed_frames']
 assert t['audio_underruns']==v['audio_underruns']==dict(music=0,effects=[0,0])
 assert sum(e['compose_span_calls'] for e in t['evaluations'])==sum(e['compose_span_calls'] for e in v['evaluations'])
 timings[t['mode']]={key:dict(before=v[key],after=t[key]) for key in
  ('average_composed_ms','max_composed_ms','composed_over_20ms','average_evaluation_ms')}
assert set(timings)=={'moving','wound','camera-live','poses'}
audio=p['audio'];assert audio['rom_sha256']==digest and audio['loop_sfx']
a=audio['tests'][0];assert len(a['evaluations'])==12 and a['audio_underruns']==dict(music=0,effects=[0,0])
assert a['maximum_audio_service_gap_ms']<12
for e in a['evaluations']:
 for key in ('audio_before','audio_after'):
  active=e[key]['spiram_adpcm_sfx_active'];assert active&255 and active>>8
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-sid-refill-build.log').read_text())
assert tuple(map(int,budget.groups()))==(61356,3601)
layout=read('data/platform-layout.json');assert (layout['reserved'],layout['free'])==(130928,144)
evidence=R/'build/asm-sid-refill-evidence';evidence.mkdir(exist_ok=True)
for key,path in paths.items():shutil.copyfile(R/path,evidence/(key+'.json'))
sources=('platform/sid_refill.s','platform/sid.inc','platform/audio.c','tools/build_sfa.py',
 'tests/check_sid_refill_asm.py','tools/summarize_sid_refill.py','docs/assembly-sid-refill.md','README.md')
report=dict(passed=True,rom_sha256=digest,baseline_sha256=old_sha,flash=61356,flash_free=84,static_sram=3601,
 spi_reserved=130928,spi_free=144,stack=n['stack_watermark'],online_stack=net['stack_watermark'],
 producer_model=m,timings=timings,maximum_two_effect_service_gap_ms=a['maximum_audio_service_gap_ms'],
 all_frames_within_20ms=all(t['max_composed_ms']<=20 for t in p['after']['tests']),adopted=True,published=False,
 proofs={key:'build/asm-sid-refill-evidence/'+key+'.json' for key in paths},input_proofs=paths,
 source_sha256={f:sha(R/f) for f in sources})
(R/'build/asm-sid-refill-summary.json').write_text(json.dumps(report,indent=2)+'\n')
snapshot=R/'build/asm-sid-refill-artifacts';snapshot.mkdir(exist_ok=True)
for f in sources:shutil.copyfile(R/f,snapshot/Path(f).name)
for f in ('BARBARIA.uze','Barbarian.elf','Barbarian.sym','Barbarian.lss'):shutil.copyfile(R/'default'/f,snapshot/f)
shutil.copyfile(R/'default/sfa/compositor_layout.inc',snapshot/'compositor_layout.inc')
print(json.dumps(report,indent=2))
