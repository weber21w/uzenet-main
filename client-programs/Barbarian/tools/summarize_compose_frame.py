"""Freeze exact-ROM evidence for assembly frame-level compositor dispatch."""
from pathlib import Path
import hashlib,json,re,shutil,zipfile
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
old=R/'build/asm-frame-before';digest=sha(R/'default/BARBARIA.uze');old_sha=sha(old/'BARBARIA.uze')
prior=read('build/asm-sid-refill-summary.json');assert old_sha==prior['rom_sha256']
assert (old/'compositor.s').read_bytes()==(R/'platform/compositor.s').read_bytes()
for f in ('platform/sid_refill.s','platform/sid.inc','platform/audio.c'):
 assert sha(R/f)==prior['source_sha256'][f],f
assert (R/'default/BARBARIA.uze').read_bytes()[61952:]==(old/'BARBARIA.uze').read_bytes()[61952:]
with zipfile.ZipFile(R/'build/publication-20261028-build19-final/barbarian-source-build19.zip') as z:
 assert z.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes()
room=re.search(r'Room test evidence: .*?(/build/network-room/[^\s]+)',(R/'build/asm-frame-network.log').read_text())[1][1:]
paths=dict(native='build/asm-frame-native/results.json',pause='build/pause-native/results.json',
 network=room+'/results.json',model='build/asm-frame-check.json',scanout='build/linear-scanout-check.json',
 before='build/asm-sid-refill-trace/results.json',after='build/asm-frame-trace/results.json',
 audio='build/asm-frame-audio/results.json',host='build/scaling-check/results.json')
p={k:read(v) for k,v in paths.items()}
for k in ('native','pause','network','model','scanout'):
 assert p[k]['passed'] and p[k]['rom_sha256']==digest,k
assert p['model']['baseline_sha256']==p['scanout']['baseline_sha256']==old_sha
m=p['model'];assert m['cases']==2000 and m['row_calls']==116540 and m['slower_cases']==0
assert m['maximum_explicit_stack_bytes']==dict(old=71,new=60)
assert all(m[k] for k in ('exact_application_memory','exact_helper_arguments_and_order',
 'exact_cursor_progress','exact_hud_and_audio_cadence','abi_preserved'))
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
host=p['host'];assert host['passed'] and host['cases']==16416 and host['blade_cases']==2736
assert host['wound_history_cases']==8640 and host['foreground_cases']==600 and host['rows_per_audio_check']==4
before={t['mode']:t for t in p['before']['tests']};timings={};traffic={};scanouts={}
assert p['before']['rom_sha256']==old_sha and p['after']['rom_sha256']==digest
for t in p['after']['tests']:
 v=before[t['mode']];assert len(t['evaluations'])==len(v['evaluations'])==48
 assert t['endpoint']==v['endpoint']=='render-return' and t['composed_frames']==v['composed_frames']
 assert t['audio_underruns']==v['audio_underruns']==dict(music=0,effects=[0,0])
 assert sum(e['compose_span_calls'] for e in t['evaluations'])==sum(e['compose_span_calls'] for e in v['evaluations'])
 timings[t['mode']]={key:dict(before=v[key],after=t[key]) for key in
  ('average_composed_ms','max_composed_ms','composed_over_20ms','average_evaluation_ms')}
 traffic[t['mode']]=dict(before=v['foreground_spi'],after=t['foreground_spi'])
 scanouts[t['mode']]=dict(before=v['function_entry_hits']['walk_video'],after=t['function_entry_hits']['walk_video'])
assert set(timings)=={'moving','wound','camera-live','poses'}
audio=p['audio'];assert audio['rom_sha256']==digest and audio['loop_sfx']
a=audio['tests'][0];assert len(a['evaluations'])==12 and a['audio_underruns']==dict(music=0,effects=[0,0])
assert a['maximum_audio_service_gap_ms']<12
for e in a['evaluations']:
 for key in ('audio_before','audio_after'):
  active=e[key]['spiram_adpcm_sfx_active'];assert active&255 and active>>8
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-frame-build.log').read_text())
assert tuple(map(int,budget.groups()))==(61256,3601)
layout=read('data/platform-layout.json');assert (layout['reserved'],layout['free'])==(130928,144)
evidence=R/'build/asm-frame-evidence';evidence.mkdir(exist_ok=True)
for key,path in paths.items():shutil.copyfile(R/path,evidence/(key+'.json'))
sources=('platform/compose_frame.s','platform/compositor.inc','tools/build_sfa.py',
 'tests/check_compose_frame.py','tools/summarize_compose_frame.py','docs/assembly-frame-dispatch.md','README.md')
report=dict(passed=True,rom_sha256=digest,baseline_sha256=old_sha,flash=61256,flash_free=184,static_sram=3601,
 spi_reserved=130928,spi_free=144,stack=n['stack_watermark'],online_stack=net['stack_watermark'],
 frame_model=m,timings=timings,foreground_spi=traffic,scanout_entries=scanouts,maximum_two_effect_service_gap_ms=a['maximum_audio_service_gap_ms'],
 all_frames_within_20ms=all(t['max_composed_ms']<=20 for t in p['after']['tests']),adopted=True,published=False,
 proofs={key:'build/asm-frame-evidence/'+key+'.json' for key in paths},input_proofs=paths,
 source_sha256={f:sha(R/f) for f in sources})
(R/'build/asm-frame-summary.json').write_text(json.dumps(report,indent=2)+'\n')
snapshot=R/'build/asm-frame-artifacts';snapshot.mkdir(exist_ok=True)
for f in sources:shutil.copyfile(R/f,snapshot/Path(f).name)
for f in ('BARBARIA.uze','Barbarian.elf','Barbarian.sym','Barbarian.lss'):shutil.copyfile(R/'default'/f,snapshot/f)
shutil.copyfile(R/'default/sfa/compositor_layout.inc',snapshot/'compositor_layout.inc')
print(json.dumps(report,indent=2))
