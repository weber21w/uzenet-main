"""Record the resident-pose backend's matching-ROM validation evidence."""
from pathlib import Path
import hashlib,json
R=Path(__file__).resolve().parents[1]
sha=hashlib.sha256((R/'default/BARBARIA.uze').read_bytes()).hexdigest()
def read(name):return json.loads((R/name).read_text())
native='build/render50-resident-verified/results.json'
if not (R/native).exists():
 print('Native gameplay validation still running.')
 print((R/'build/render50-resident-verified.log').read_text()[-1200:])
 raise SystemExit(0)
n=read(native);assert n['passed'] and n['rom_sha256']==sha,native
audio='build/render50-resident-verified-audio/results.json'
a=read(audio);assert a['passed'] and a['rom_sha256']==sha
assert a['gameplay_effects']['all_24'] and a['gameplay_effects']['both_lanes']
assert len(n['avr_gameplay_cases'])==113
assert n['scrolling']['passed'] and n['menus']['passed']
assert n['stack_watermark']['untouched_margin']>=128
assets='build/render50-resident-assets/results.json'
assert read(assets)['passed'] and read(assets)['rom_sha256']==sha
pairs='build/blit-pairs-check.json'
assert read(pairs)['passed'] and read(pairs)['rom_sha256']==sha
rooms=[p for p in sorted((R/'build/network-room').glob('*/results.json'))
 if (v:=json.loads(p.read_text())).get('passed') and v.get('rom_sha256')==sha]
assert rooms
room=rooms[-1].relative_to(R).as_posix()
music='build/sid/stream-check.json'
assert read(music)['passed'] and read(music)['spi_ring_bytes']==1024
assert read(music)['simulated_sd_outage_ms']==100
measurement='build/render50-resident-measured/results.json'
m=read(measurement);assert m['rom_sha256']==sha
baseline={'moving':51.2161,'camera':88.5523,'wound':75.1710}
timings={t['mode']:dict(average_ms=t['average_render_ms'],maximum_ms=t['max_render_ms'],
 published16_average_ms=baseline.get(t['mode'])) for t in m['tests']}
report=dict(published=False,target_50hz_achieved=False,resident_backend_implemented=True,
 rom_sha256=sha,flash_bytes=61374,static_sram_bytes=3603,
 stack_watermark=n['stack_watermark'],spi=read('data/platform-layout.json'),
 music_control_ring_bytes=1024,pose_bytes=22323,animation_pose_sd_reads=False,
 hardware_tested=False,workload_timings=timings,
 timing_scope='Render entry through next input entry, including IRQ/audio/scheduler time; not a measured presentation rate',
 native_gameplay_cases=113,validation=dict(native=native,audio=audio,assets=assets,
 blitter=pairs,music=music,network=room,measurements=measurement,
 scaling='build/scaling-check/results.json',blood='build/blood-check.json'),
 presentation=n.get('combat_performance',n.get('performance')))
for path in ('build/render50-resident-summary.json','build/render50-summary.json'):
 p=R/path
 if path.endswith('/render50-summary.json') and not (R/'build/render50-pre-resident-summary.json').exists():
  (R/'build/render50-pre-resident-summary.json').write_bytes(p.read_bytes())
 p.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','target_50hz_achieved','native_gameplay_cases','stack_watermark','workload_timings')},indent=2))
