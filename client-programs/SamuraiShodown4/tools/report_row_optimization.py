"""Compare instruction profiles and individual scene deadline traces."""
import collections,hashlib,html,json
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
current=sha(O/'SFA2.uze');baseline=json.loads((O/'combat-profile-0-baseline.json').read_text())['rom_sha256']
cases=[];tables=[]
for identity,title in ((0,'Ryu vs Ken'),(12,'Dhalsim mirror')):
 versions=[]
 for tag,symbols,rom in (('baseline','profile-baseline.sym',baseline),('rows','SFA2-walk.sym',current)):
  p=json.loads((O/f'combat-profile-{identity}-{tag}.json').read_text())
  d=json.loads((O/f'scene-deadlines-{identity}-{tag}.json').read_text())
  assert p['rom_sha256']==d['rom_sha256']==rom
  sy={a[-1]:int(a[0],16)//2 for l in (O/symbols).read_text().splitlines() if len(a:=l.split()) in (3,4)}
  hits={s['pc']:s['hits'] for s in p['samples']}
  # Repeated-raster timestamps must retain exact physical field cadence.
  for a,b in zip(d['misses'],d['misses'][1:]):
   assert b['cycle']-a['cycle']==(b['field']-a['field'])*476840
  functions={x['name']:x for x in p['functions']}
  calls={n:hits.get(sy[n],0) for n in ('Row','Span','AudioRead','AudioWrite','AudioBlit','spiramri_loop','spiramwf_loop')}
  v=dict(version=tag,rom_sha256=rom,average_fps=p['presentations']*28636360/p['total_cycles'],
   repeated_rasters=d['repeated_rasters'],fields=d['fields'],scene_ms=d['scene_ms'],miss_phases=d['miss_phases'],
   row_span_ms_per_presentation=sum(functions[n]['ms_per_presentation'] for n in ('Row','Span')),
   cycles_per_call={n:functions[n]['cycles']/calls[n] for n in ('Row','Span')},calls=calls,
   per_presentation={n:count/p['presentations'] for n,count in calls.items()},
   late_rows=dict(collections.Counter(x['line'] for x in d['misses'])))
  versions.append(v)
  slow=sorted(enumerate(d['scenes']),key=lambda x:x[1]['elapsed_ms'],reverse=True)[:12]
  tables.append(f'<h3>{title}: {tag}, twelve slowest scenes</h3><table><tr><th>Scene</th><th>Elapsed ms</th><th>Logic/poses ms</th><th>Pose IDs</th><th>Dirty rows</th><th>Raster crossings</th></tr>'+''.join(
   f'<tr><td>{i}</td><td>{s["elapsed_ms"]:.3f}</td><td>{s["logic_poses_ms"]:.3f}</td><td>{s["poses"][0]+256*s["poses"][1]}, {s["poses"][2]+256*s["poses"][3]}</td><td>{s["dirty_top"]}–{s["dirty_bottom"]-1}</td><td>{s["raster_crossings"]}</td></tr>' for i,s in slow)+'</table>')
 cases.append(dict(title=title,versions=versions))
# Exhaustive clipping equivalence over the full signed origin domain, including
# offscreen throws, empty sprites and all visible rows. No target instructions.
assert all((y>=top and y<top+h)==(((y-top)&255)<h) for y in range(16,128) for top in range(-128,128) for h in range(129))
rows=''.join(f'<tr><td>{c["title"]}</td><td>{v["version"]}</td><td>{v["repeated_rasters"]}/240</td><td>{v["scene_ms"]["p95"]:.3f}</td><td>{v["scene_ms"]["maximum"]:.3f}</td><td>{v["row_span_ms_per_presentation"]:.3f}</td><td>{v["average_fps"]:.2f}</td></tr>' for c in cases for v in c['versions'])
doc='''<!doctype html><meta charset="utf-8"><title>SFA2 row optimization and scene deadlines</title>
<style>body{font:16px system-ui;max-width:1100px;margin:30px auto;padding:0 20px;color:#192633}table{border-collapse:collapse;width:100%;margin:18px 0}th,td{padding:8px;border-bottom:1px solid #ddd;text-align:right}th:first-child,td:first-child{text-align:left}code{overflow-wrap:anywhere}</style>
<h1>Row/Span optimization — full 118-line display</h1>
<p>Priority: recurring worst-case combat scenes and missed presentation deadlines. These samples are not an exhaustive worst-case bound for the full roster.</p>
<p>Cache the scene background address, reuse unsigned sprite row offsets and horizontal origins, narrow framebuffer-bank indexing, and combine dirty spans separated by at most eight pixels. The merge exchanges up to four additional background bytes per read/write for fewer transactions. It does not guarantee fewer total bytes.</p>
<table><tr><th>Combat</th><th>Version</th><th>Repeated fields</th><th>Scene p95 ms</th><th>Scene max ms</th><th>Row+Span self ms/presentation</th><th>Standard FPS</th></tr>'''+rows+'''</table>
<p>All observed misses occurred during composition. Late Ryu/Ken scenes were still processing rows near the fighters' lower bodies. No raster-height reduction, simulation throttling, or audio changes were used.</p>
<h2>Measurement interpretation</h2><p>Profiles count exact executed AVR instruction cycles. Function costs are exclusive and omit callees. Scene tracing uses zero-byte debugger labels; elapsed scene time includes raster interrupts, bus stalls and scheduler waits. It is not pure drawing CPU time. A repeated field means the presentation counter did not change between consecutive scanout entries.</p>
<p>Both tests hold right for 120 fields and down for 120. The trace changes input at scanout entry, whereas the standard throughput benchmark changes at the emulator's frame boundary. Their combat paths differ; compare before/after only within the same protocol. Changed render cadence can also change snapshot batching and pose distribution, so totals are not identical-scene microbenchmarks.</p>
<p>The modest tail-latency reduction does not reach 60 new presentations/sec. Next: replay the specific late poses with their old/new bounds, including large overlaps, projectiles and super background transitions; then optimize the largest bounded composition batches. Spare cycles in cheap scenes cannot repay a missed field.</p>'''+''.join(tables)+f'<p>Candidate ROM: <code>{current}</code></p>'
(O/'row-optimization-report.html').write_text(doc,encoding='utf-8')
report=dict(passed=True,rom_sha256=current,baseline_rom_sha256=baseline,screen_lines=118,clipping_equivalence=True,cases=cases)
(O/'row-optimization-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
