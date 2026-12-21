"""Freeze the linked graphics-burst candidate and its exact-ROM checks."""
from pathlib import Path
import hashlib,json,re,shutil
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
digest=sha(R/'default/BARBARIN.UZE')
old=R/'build/asm-graphics-before'
baseline=sha(old/'BARBARIA.uze')
assert baseline==read('build/asm-presentation-summary.json')['rom_sha256']
assert (R/'default/BARBARIN.UZE').read_bytes()[61952:]==(old/'BARBARIA.uze').read_bytes()[61952:]
room=re.search(r'Room test evidence: .*?(/build/network-room/[^\s]+)',(R/'build/asm-graphics-renamed-network.log').read_text())[1][1:]
paths=dict(model='build/asm-graphics-check.json',native='build/asm-graphics-renamed-native/results.json',
 pause='build/pause-native/results.json',network=room+'/results.json',scanout='build/linear-scanout-check.json',
 before='build/asm-presentation-final-trace/results.json',after='build/asm-graphics-renamed-trace/results.json',
 audio='build/asm-graphics-renamed-audio/results.json')
p={k:read(v) for k,v in paths.items()}
for k in ('model','native','pause','network','scanout'):
 assert p[k]['passed'] and p[k]['rom_sha256']==digest,k
for k in ('after','audio'):assert p[k]['rom_sha256']==digest,k
assert p['before']['rom_sha256']==baseline
m=p['model'];assert m['baseline_sha256']==baseline and m['cases']==1800 and m['irq_cases']==780
for key in ('exact_spi_stream','exact_memory','abi_preserved','all_nonzero_u8_lengths',
 'no_early_read_write_or_deselect','no_raster_collisions','no_interrupt_masking','busy_covers_cs'):
 assert m[key],key
assert (m['header_byte_clocks'],m['read_byte_clocks'],m['write_byte_clocks'])==(17,18,17)
for k in ('read','write'):assert m['metrics'][k]['after_cycles']<m['metrics'][k]['before_cycles']
n=p['native'];assert len(n['avr_gameplay_cases'])==113
assert all(n[k]['passed'] for k in ('menus','scrolling','life_bars','consistent_motion','drag'))
assert abs(n['combat_performance']['game_hz']-50)<=.2 and not n['combat_performance']['deadline_misses']
assert n['sid_music']['final_underruns']==0 and n['avr_audio']['sfx_underruns']==[0,0]
assert n['cadence']['video_fields']==120 and abs(n['cadence']['game_updates']-100)<=n['cadence']['boundary_tick_tolerance']
fx=n['gameplay_effects'];assert fx['passed'] and len(fx['effects'])==24
assert all(e['exact_dac_match'] and e['neutral_tail'] for e in fx['effects'])
assert n['stack_watermark']['untouched_margin']>=128
pause=p['pause'];assert pause['exact_frame_restored'] and pause['background_and_blood_preserved'] and not pause['raster_misses']
net=p['network'];assert net['pause_menu']['passed'] and net['matched_settled_checks']==5
assert net['music_underruns']==[0,0] and all(v['untouched_margin']>=128 for v in net['stack_watermark'])
assert p['scanout']['cases']==56 and p['scanout']['exact_spi_and_dac_cycles'] and p['scanout']['baseline_sha256']==baseline
b={t['mode']:t for t in p['before']['tests']};timings={}
for t in p['after']['tests']:
 v=b[t['mode']];assert len(t['evaluations'])==len(v['evaluations'])==48
 assert t['endpoint']==v['endpoint']=='render-return' and t['composed_frames']==v['composed_frames']
 assert t['audio_underruns']==v['audio_underruns']==dict(music=0,effects=[0,0])
 assert sum(e['compose_span_calls'] for e in t['evaluations'])==sum(e['compose_span_calls'] for e in v['evaluations'])
 timings[t['mode']]={k:dict(before=v[k],after=t[k]) for k in
  ('average_composed_ms','max_composed_ms','composed_over_20ms','average_evaluation_ms')}
assert set(timings)=={'moving','wound','camera-live','poses'}
a=p['audio'];assert a['loop_sfx'] and len(a['tests'])==1
a=a['tests'][0];assert len(a['evaluations'])==12 and a['audio_underruns']==dict(music=0,effects=[0,0])
assert a['maximum_audio_service_gap_ms']<12
for e in a['evaluations']:
 for key in ('audio_before','audio_after'):
  active=e[key]['spiram_adpcm_sfx_active'];assert active&255 and active>>8
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/asm-graphics-renamed-build.log').read_text())
assert tuple(map(int,budget.groups()))==(61372,3601)
layout=read('data/platform-layout.json');assert (layout['reserved'],layout['free'])==(130928,144)
evidence=R/'build/asm-graphics-evidence';evidence.mkdir(exist_ok=True)
for k,path in paths.items():shutil.copyfile(R/path,evidence/(k+'.json'))
sources=('platform/graphics_bus.s','platform/kernel/spiram.s','platform/main.c','tools/build_sfa.py','tools/profile_render.py',
 'tests/check_graphics_bursts.py','tests/sfa_avr_model.py','tools/summarize_graphics_bursts.py','docs/assembly-graphics-bursts.md')
report=dict(passed=True,rom_sha256=digest,baseline_sha256=baseline,flash=61372,flash_free=68,static_sram=3601,
 spi_reserved=130928,spi_free=144,stack=n['stack_watermark'],online_stack=net['stack_watermark'],
 timings=timings,maximum_two_effect_service_gap_ms=a['maximum_audio_service_gap_ms'],
 all_frames_within_20ms=all(t['max_composed_ms']<=20 for t in p['after']['tests']),
 adopted=True,published=False,proofs={k:'build/asm-graphics-evidence/'+k+'.json' for k in paths},
 input_proofs=paths,source_sha256={f:sha(R/f) for f in sources})
(R/'build/asm-graphics-summary.json').write_text(json.dumps(report,indent=2)+'\n')
snapshot=R/'build/asm-graphics-artifacts';snapshot.mkdir(exist_ok=True)
for f in sources:shutil.copyfile(R/f,snapshot/Path(f).name)
for f in ('BARBARIN.UZE','Barbarian.elf','Barbarian.sym','Barbarian.lss'):
 shutil.copyfile(R/'default'/f,snapshot/f)
print(json.dumps(report,indent=2))
