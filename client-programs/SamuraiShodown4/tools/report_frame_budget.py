"""Summarize bounded optional-work deferral against the published pipeline ROM."""
import hashlib,html,json
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';evidence={}
def read(name):
 p=O/name;evidence[name]=hashlib.sha256(p.read_bytes()).hexdigest();return json.loads(p.read_text())
before=read('deferral-baseline-published.json');baseline=read('deferral-baseline-performance-checks.json')
after=read('expanded-performance-checks.json');probe=read('frame-budget-emulator-checks.json')
assert baseline['rom_sha256']==before['rom_sha256']
assert after['rom_sha256']==probe['rom_sha256']
cases=[]
for identity,label in ((0,'Ryu / Ken'),(12,'Dhalsim mirror')):
 old=read(f'scene-deadlines-{identity}-pipeline.json');new=read(f'scene-deadlines-{identity}-deferral.json')
 assert old['rom_sha256']==before['rom_sha256'] and new['rom_sha256']==after['rom_sha256']
 cases.append(dict(identity=identity,label=label,
  before_fps=next(c['render_fps'] for c in baseline['cases'] if c['identity']==identity),
  after_fps=next(c['render_fps'] for c in after['cases'] if c['identity']==identity),
  before_repeated_fields=old['repeated_rasters'],after_repeated_fields=new['repeated_rasters'],
  max_consecutive_repeats=new['max_consecutive_repeats'],
  before_scene_ms=old['scene_ms'],after_scene_ms=new['scene_ms'],
  hud_deferred_scenes=sum(s['hud_deferred'] for s in new['scenes']),fields=new['fields']))
native=read('frame-budget-native-checks.json');assert native['passed']
memory=read('memory.json');roster=read('roster-probe-checks.json');assert roster['passed'] and roster['rom_sha256']==after['rom_sha256']
report=dict(passed=True,rom_sha256=after['rom_sha256'],previous_rom_sha256=before['rom_sha256'],
 policy='More than one queued input tick triggers two optional-work deferrals, then a compulsory refresh. Any compulsory tick refreshes the snapshot HUD. Menus, prefight, round delays and asset loads bypass or reset the policy.',
 gameplay='Every queued human input still runs GameTick/GameStep, audio events and simulation clocks. CPU holds its previous buttons during deferral; scheduled attack/cancel checks remain pending and recheck current legality. HUD retains its cached values and polling phase until refreshed.',
 cases=cases,probe=probe,memory=memory,
 flash_delta=memory['flash_bytes']-before['memory']['flash_bytes'],
 sram_delta=memory['static_sram_bytes']-before['memory']['static_sram_bytes'],
 stack_guard_bytes=roster['stack_guard_bytes'],evidence_sha256=evidence,
 limitations=['Two simulation ticks is the maximum additional scheduling deferral, not a bound on wall-clock render latency or the existing four-phase HUD polling period.',
 'The deterministic fixture injects queued inputs; it does not demonstrate recovery from a measured worst-case renderer stall.',
 'Live throughput and repeated-field counts are unchanged in these samples. Both baseline and candidate already avoid back-to-back misses here.',
 'CPU reaction can be two ticks later; human input and combat simulation remain scheduled. Full-roster 60 FPS and real-hardware behavior are not established.'])
(O/'frame-budget-checks.json').write_text(json.dumps(report,indent=2))
rows=''.join(f'<tr><td>{c["label"]}</td><td>{c["before_fps"]:.2f} → {c["after_fps"]:.2f}</td><td>{c["before_repeated_fields"]} → {c["after_repeated_fields"]}</td><td>{c["max_consecutive_repeats"]}</td><td>{c["hud_deferred_scenes"]}</td></tr>' for c in cases)
page=f'''<!doctype html><meta charset="utf-8"><title>SFA2 bounded catch-up work</title>
<style>body{{font:17px/1.55 system-ui;max-width:1000px;margin:48px auto;padding:0 24px;color:#17212b}}table{{border-collapse:collapse;width:100%}}td,th{{padding:12px;border-bottom:1px solid #ccc;text-align:left}}code{{background:#eee;padding:2px 5px}}</style>
<h1>Bounded CPU and HUD deferral</h1><p>{html.escape(report['policy'])}</p>
<p>{html.escape(report['gameplay'])}</p>
<table><tr><th>Combat sample</th><th>Standard FPS</th><th>Repeated fields / 240</th><th>Longest repeat streak</th><th>Deferred HUD scenes</th></tr>{rows}</table>
<p>Standard throughput and deadline tracing are separate protocols. Rendering remains 118 lines.</p>
<p>Flash: {memory['flash_bytes']:,} bytes (+{report['flash_delta']}, {memory['application_flash_free']} free). Static SRAM: {memory['static_sram_bytes']:,} bytes (+{report['sram_delta']}). Combat retained {report['stack_guard_bytes']} stack-guard bytes.</p>
<p>The AVR backlog fixture executes CPU deferral flags <code>{probe['first_cpu_decisions']}</code>, retains then updates the HUD, and executes the postponed tick-16 attack decision on tick 18. Decision-prefix cycle counts: <code>{probe['decision_prefix_cycles']}</code>. These include work from GameTick entry to GameStep entry in that fixture, not whole-tick costs.</p>
<p>Native validation exhausts 65,536 lateness patterns and batches of 1–8 inputs, checks simulation/input equivalence, delayed decisions, cancel checks, hitstop and reset. Live framebuffer/HUD comparison, frontend, announcements, loading, raster, projectile and audio checks accompany the release.</p>
<ul>{''.join('<li>'+html.escape(x)+'</li>' for x in report['limitations'])}</ul>
<p>ROM: <code>{report['rom_sha256']}</code></p>'''
(O/'frame-budget-report.html').write_text(page,encoding='utf-8')
print(json.dumps({k:v for k,v in report.items() if k not in ('probe','evidence_sha256')},indent=2))
