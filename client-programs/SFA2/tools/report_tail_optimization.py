"""Report identical-scene renderer costs and live presentation deadlines."""
import hashlib,json
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
current=sha(O/'SFA2.uze');cases=[];replays=[];evidence={}
def read(name):
 p=O/name;evidence[name]=sha(p);return json.loads(p.read_text())
for identity,title in ((0,'Ryu vs Ken'),(12,'Dhalsim mirror')):
 before=read(f'scene-deadlines-{identity}-tail-baseline.json')
 after=read(f'scene-deadlines-{identity}-tail.json')
 assert before['passed'] and after['passed'] and after['rom_sha256']==current
 assert before['fields']==after['fields']==240
 cases.append(dict(title=title,before={k:before[k] for k in ('rom_sha256','repeated_rasters','scene_ms')},
  after={k:after[k] for k in ('rom_sha256','repeated_rasters','scene_ms','miss_phases')}))
 b=read(f'replay-{identity}-before-checks.json');a=read(f'replay-{identity}-packed-o2-checks.json')
 assert b['passed'] and a['passed'] and a['rom_sha256']==current
 assert b['rom_sha256']==before['rom_sha256']==a['source_rom_sha256']
 for old,new in zip(b['scenes'],a['scenes']):
  assert old['scene']==new['scene'] and old['pixels_sha256']==new['pixels_sha256']
  assert new['foreground_cycles']<old['foreground_cycles']
  costs=[];spi=[]
  for tag in ('before','packed-o2'):
   d=read(f'combat-profile-replay-{identity}-{old["scene"]}-{tag}.json')
   costs.append(sum(x['cycles'] for x in d['functions'] if x['name'] in ('Row','Span')))
   spi.append(next(x['cycles'] for x in d['buckets'] if x['name']=='SPI transfers'))
  replays.append(dict(title=title,scene=old['scene'],poses=[new['poses'][0]+256*new['poses'][1],new['poses'][2]+256*new['poses'][3]],
   before_cycles=old['foreground_cycles'],after_cycles=new['foreground_cycles'],saved_percent=new['foreground_saved_percent'],
   row_span_cycles=costs,row_span_saved_percent=(1-costs[1]/costs[0])*100,spi_cycles=spi,pixels_sha256=new['pixels_sha256']))
assert len(replays)==6
memory=read('memory.json')
rows=''.join(f'<tr><td>{c["title"]}</td><td>{c["before"]["repeated_rasters"]} → {c["after"]["repeated_rasters"]}</td><td>{c["before"]["scene_ms"]["p95"]:.2f} → {c["after"]["scene_ms"]["p95"]:.2f}</td><td>{c["before"]["scene_ms"]["maximum"]:.2f} → {c["after"]["scene_ms"]["maximum"]:.2f}</td></tr>' for c in cases)
fixed=''.join(f'<tr><td>{r["title"]} / {r["scene"]}</td><td>{r["poses"]}</td><td>{r["before_cycles"]:,} → {r["after_cycles"]:,}</td><td>{r["saved_percent"]:.2f}%</td><td>{r["row_span_saved_percent"]:.2f}%</td></tr>' for r in replays)
doc='''<!doctype html><meta charset="utf-8"><title>SFA2 worst-scene optimization</title>
<style>body{font:16px system-ui;max-width:1100px;margin:32px auto;padding:0 20px;color:#172737}table{border-collapse:collapse;width:100%;margin:20px 0}td,th{padding:10px;border-bottom:1px solid #ccd5df;text-align:right}td:first-child,th:first-child{text-align:left}code{overflow-wrap:anywhere}</style>
<h1>Worst-scene optimization — 118 lines retained</h1>
<p>Row and Span now use packed-byte horizontal coordinates. All edges/origins are even, and the 400-pixel world fits in 200 bytes, allowing 8-bit clipping and deltas. Actor/physics coordinates stay unchanged. Span alone uses O2; the rest of the firmware keeps its existing compiler settings.</p>
<h2>Live deadlines</h2><table><tr><th>Workload</th><th>Repeated fields / 240</th><th>Scene p95 ms</th><th>Longest scene ms</th></tr>'''+rows+'''</table>
<p>A repeated field means no new buffer was presented between consecutive scanout entries. Both versions retain exact 476,840-cycle field cadence. Scene elapsed time includes raster interrupts and waits. The traces use identical right/down input schedules, but improved rendering changes snapshot batching and may change which poses are sampled.</p>
<h2>Replay of six captured late scenes</h2><table><tr><th>Workload / scene</th><th>Pose IDs</th><th>Foreground cycles</th><th>Saved</th><th>Row + Span self saved</th></tr>'''+fixed+'''</table>
<p>For each pair, restore the same renderer globals by symbol name and clear the destination framebuffer. Run Row through Present against the same resident graphics. All six resulting framebuffer hashes match. Foreground cycles exclude scanout, interrupt, field-wait and SPI-boundary-check/wait buckets; they include renderer helpers and foreground audio service. Replay elapsed time is deliberately not compared, because the raster entry phase differs.</p>
<p>A shared per-row actor cache was rejected after making the captured scenes slightly slower. Converting only Span was also slower; the saving requires packed-byte coordinates through Row and Span together. These are measured samples, not a full-roster worst-case bound.</p>
<h2>Remaining work</h2><p>Some scenes still need two fields. SPI transfer work now accounts for roughly half the foreground cycles in these heavy snapshots. The next substantial gain needs less transfer/setup work or a cheaper blend path. Keep using identical-scene pixel comparisons plus live deadlines; spare time on cheap scenes does not repay a late one.</p>'''+f'<p>Flash: {memory["flash_bytes"]:,} bytes ({memory["application_flash_free"]} free). Static SRAM: {memory["static_sram_bytes"]:,} bytes; unchanged from the previous published build. No screen-height, gameplay-rate or audio changes.</p><p>ROM SHA-256: <code>{current}</code></p>'
(O/'tail-optimization-report.html').write_text(doc,encoding='utf-8')
report=dict(passed=True,rom_sha256=current,screen_lines=118,cases=cases,replays=replays,memory=memory,evidence_sha256=evidence)
(O/'tail-optimization-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(dict(cases=cases,foreground_saved_percent=[r['saved_percent'] for r in replays],report=str(O/'tail-optimization-report.html')),indent=2))
