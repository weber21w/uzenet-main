"""Freeze exact-ROM evidence for stack-free presentation helpers."""
from pathlib import Path
import hashlib,json,re,shutil,zipfile
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
old=R/'build/asm-presentation-before';digest=sha(R/'default/BARBARIA.uze');old_sha=sha(old/'BARBARIA.uze')
prior=read('build/asm-frame-summary.json');assert old_sha==prior['rom_sha256']
for f in ('platform/compose_frame.s','platform/compositor.inc'):
 assert sha(R/f)==prior['source_sha256'][f],f
sid=read('build/asm-sid-refill-summary.json')
for f in ('platform/sid_refill.s','platform/sid.inc','platform/audio.c'):
 assert sha(R/f)==sid['source_sha256'][f],f
assert (R/'default/BARBARIA.uze').read_bytes()[61952:]==(old/'BARBARIA.uze').read_bytes()[61952:]
with zipfile.ZipFile(R/'build/publication-20261028-build19-final/barbarian-source-build19.zip') as z:
 assert z.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes()
symbols={v[-1]:v[1] for l in (R/'default/Barbarian.sym').read_text().splitlines() if len(v:=l.split())==3}
assert all(symbols[n]=='B' for n in ('walkPosition','walkValid','walkGroup'))
initial=(R/'build/asm-presentation-initial/BARBARIA.uze').read_bytes();rom=(R/'default/BARBARIA.uze').read_bytes()
initial_diffs=[i for i,(a,b) in enumerate(zip(initial,rom)) if a!=b]
assert initial_diffs==[334,335,336,337,1311,1312,1313,1314]
room=re.search(r'Room test evidence: .*?(/build/network-room/[^\s]+)',(R/'build/asm-presentation-final-network.log').read_text())[1][1:]
paths=dict(native='build/asm-presentation-final-native/results.json',pause='build/pause-native/results.json',
 network=room+'/results.json',model='build/asm-presentation-check.json',scanout='build/linear-scanout-check.json',
 before='build/asm-frame-trace/results.json',after='build/asm-presentation-final-trace/results.json',
 audio='build/asm-presentation-final-audio/results.json',host='build/walk-motion-check.json')
p={k:read(v) for k,v in paths.items()}
for k in ('native','pause','network','model','scanout'):
 assert p[k]['passed'] and p[k]['rom_sha256']==digest,k
m=p['model'];assert m['baseline_sha256']==p['scanout']['baseline_sha256']==old_sha
assert (m['coordinate_inputs'],m['axis_cases'],m['walk_cases'],m['sprite_cases'])==(65536,7000,8192,14000)
assert m['exact_memory'] and m['exact_results'] and m['abi_preserved'] and m['assembly_leaf_instructions_audited']
assert m['assembly_saved_stack_bytes']==0 and all(v['slower_cases']==0 for v in m['metrics'].values())
assert sha(R/'build/asm-presentation-reference/walk.c')==m['walk_reference_sha256']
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
host=p['host'];assert host['passed'] and host['immutable_gameplay'] and host['walk_states']==20
assert '21046 immutable-state renders' in (R/'build/asm-presentation-host-motion.log').read_text()
before={t['mode']:t for t in p['before']['tests']};timings={};scanouts={};cpu_groups={}
assert p['before']['rom_sha256']==old_sha and p['after']['rom_sha256']==digest
def presentation_cycles(t):
 names={'BarbarianRenderFrame','GridScreenX','SmoothAxis','SmoothWalkX','BlitSprite'}
 return sum(v['cycles'] for v in t['functions'] if v['name'] in names or 'divmodhi4' in v['name'] or 'divmodqi4' in v['name'])
for t in p['after']['tests']:
 v=before[t['mode']];assert len(t['evaluations'])==len(v['evaluations'])==48
 assert t['endpoint']==v['endpoint']=='render-return' and t['composed_frames']==v['composed_frames']
 assert t['audio_underruns']==v['audio_underruns']==dict(music=0,effects=[0,0])
 assert sum(e['compose_span_calls'] for e in t['evaluations'])==sum(e['compose_span_calls'] for e in v['evaluations'])
 timings[t['mode']]={key:dict(before=v[key],after=t[key]) for key in
  ('average_composed_ms','max_composed_ms','composed_over_20ms','average_evaluation_ms')}
 scanouts[t['mode']]=dict(before=v['function_entry_hits']['walk_video'],after=t['function_entry_hits']['walk_video'])
 b=presentation_cycles(v);a=presentation_cycles(t);assert a<b
 cpu_groups[t['mode']]=dict(before_cycles=b,after_cycles=a,saved_ms_per_evaluation=(b-a)/48/28636.36)
assert set(timings)=={'moving','wound','camera-live','poses'}
audio=p['audio'];assert audio['rom_sha256']==digest and audio['loop_sfx']
a=audio['tests'][0];assert len(a['evaluations'])==12 and a['audio_underruns']==dict(music=0,effects=[0,0])
assert a['maximum_audio_service_gap_ms']<12
for e in a['evaluations']:
 for key in ('audio_before','audio_after'):
  active=e[key]['spiram_adpcm_sfx_active'];assert active&255 and active>>8
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-presentation-build.log').read_text())
assert tuple(map(int,budget.groups()))==(61258,3601)
layout=read('data/platform-layout.json');assert (layout['reserved'],layout['free'])==(130928,144)
evidence=R/'build/asm-presentation-evidence';evidence.mkdir(exist_ok=True)
for key,path in paths.items():shutil.copyfile(R/path,evidence/(key+'.json'))
sources=('platform/presentation.s','platform/walk_motion.inc','platform/main.c','platform/fighters.inc','tools/build_sfa.py',
 'tests/check_presentation_asm.py','tests/check_walk_motion.py','tools/summarize_presentation.py','docs/assembly-presentation.md','README.md')
report=dict(passed=True,rom_sha256=digest,baseline_sha256=old_sha,flash=61258,flash_free=182,static_sram=3601,
 spi_reserved=130928,spi_free=144,stack=n['stack_watermark'],online_stack=net['stack_watermark'],
 helper_model=m,timings=timings,scanout_entries=scanouts,presentation_instruction_groups=cpu_groups,
 instruction_group_note='Render entry, four leaves and 8/16-bit division routines; excludes other callees, shared prologue/epilogue and IRQ work. Includes all 48 evaluations.',
 maximum_two_effect_service_gap_ms=a['maximum_audio_service_gap_ms'],initial_final_changed_bytes=initial_diffs,
 all_frames_within_20ms=all(t['max_composed_ms']<=20 for t in p['after']['tests']),adopted=True,published=False,
 proofs={key:'build/asm-presentation-evidence/'+key+'.json' for key in paths},input_proofs=paths,
 source_sha256={f:sha(R/f) for f in sources})
(R/'build/asm-presentation-summary.json').write_text(json.dumps(report,indent=2)+'\n')
snapshot=R/'build/asm-presentation-artifacts';snapshot.mkdir(exist_ok=True)
for f in sources:shutil.copyfile(R/f,snapshot/Path(f).name)
for f in ('BARBARIA.uze','Barbarian.elf','Barbarian.sym','Barbarian.lss'):shutil.copyfile(R/'default'/f,snapshot/f)
for f in ('walk.c','Barbarian.elf','Barbarian.sym','Barbarian.lss'):
 shutil.copyfile(R/'build/asm-presentation-reference'/f,snapshot/('reference-'+f))
print(json.dumps(report,indent=2))
