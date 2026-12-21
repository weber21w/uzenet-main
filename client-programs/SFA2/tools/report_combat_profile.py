"""Summarize the exact-cycle baseline without rerunning the emulator."""
import collections,hashlib,html,json
from pathlib import Path
from combat_profile import bucket
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(O/'SFA2.uze')==sha(R/'default/SFA2.uze')
assert (O/'SFA2-walk.elf').read_bytes()==(O/'profile-baseline.elf').read_bytes()
cases=[]
for who,title in ((0,'Ryu vs Ken'),(12,'Dhalsim mirror')):
 p=O/f'combat-profile-{who}-baseline.json';d=json.loads(p.read_text());c=collections.Counter()
 assert sum(x['cycles'] for x in d['samples'])==sum(x['cycles'] for x in d['functions'])==d['total_cycles']
 for x in d['functions']:c[bucket(x['name'])]+=x['cycles']
 d.update(rom_sha256=sha(O/'SFA2.uze'),title=title,elapsed_seconds=d['total_cycles']/28636360,
          fps=d['presentations']*28636360/d['total_cycles'],
          buckets=[dict(name=n,cycles=v,percent=v*100/d['total_cycles']) for n,v in c.most_common()])
 p.write_text(json.dumps(d,indent=2));cases.append(d)
names=['video scanout','sync/kernel ISR','audio ISR','compositor / scheduler','SPI transfers','gameplay / other','foreground audio/bus','SPI boundary checks / wait','shared helpers','field wait']
rows=''.join('<tr><td>'+html.escape(n)+'</td>'+''.join(f'<td>{next(x["percent"] for x in c["buckets"] if x["name"]==n):.2f}%</td>' for c in cases)+'</tr>' for n in names)
details=''
for c in cases:
 details+=f'<h2>{c["title"]}: {c["fps"]:.2f} FPS</h2><p>{c["presentations"]} presentations in {c["elapsed_seconds"]:.4f} seconds.</p><table><tr><th>Function (exclusive)</th><th>Total cycles</th><th>Share</th><th>ms/presentation</th></tr>'
 details+=''.join(f'<tr><td>{html.escape(x["name"])}</td><td>{x["cycles"]:,}</td><td>{x["percent"]:.3f}%</td><td>{x["ms_per_presentation"]:.4f}</td></tr>' for x in c['functions'][:35])+'</table>'
doc='''<!doctype html><meta charset="utf-8"><title>SFA2 combat cycle profile</title>
<style>body{font:16px system-ui;max-width:1000px;margin:36px auto;padding:0 20px;color:#18222c}table{border-collapse:collapse;width:100%;margin:20px 0}th,td{padding:8px 12px;border-bottom:1px solid #ddd;text-align:right}th:first-child,td:first-child{text-align:left}h1,h2{line-height:1.2}code{font-size:13px;overflow-wrap:anywhere}</style>
<h1>Combat cycle profile — 118 lines retained</h1>
<p>Exact instruction-cycle counters from CUzeBox, without firmware instrumentation. Each workload holds right for 120 video fields, then down for 120 fields, with the existing CPU opponent active. Cases run in the order Ryu, Dhalsim, so compare future runs using the same order and setup.</p>
<p><b>Primary foreground target: row/span composition and SPI transfers.</b> Together they represent about 70% of non-wait foreground cycles in these samples. Gameplay/table work is about 2–3% of total CPU time; spreading AI decisions across ticks is unlikely to yield a meaningful frame-rate improvement here.</p>
<table><tr><th>Disjoint cycle category</th><th>Ryu vs Ken</th><th>Dhalsim mirror</th></tr>'''+rows+'''</table>
<p>SPI transfers include all foreground clients (graphics, audio refill and gameplay tables). Subroutine costs are exclusive: a caller's time does not include its callees. Helper costs are not apportioned back to callers. Assembly is grouped by symbols because included raster assembly inherits the kernel source filename in debug information.</p>
<p>Scanout and interrupt timing consume about 54% of total cycles. Waiting consumes another 12–20%, but spare time on a cheap scene cannot repair a previous late presentation. These averages do not measure worst-case scene latency; a next pass should record per-scene completion time and distinguish long scenes from conservative scheduling margins.</p>
<h2>Next optimization target</h2><p>Specialize the hot Row/Span path to reduce repeated row bounds/address calculations and function-call overhead, then measure transfer volume and long-scene deadlines. Preserve SPI boundary checks, fixed raster/audio timing, and the full 118 lines. Do not throttle collision/input timing based on this profile.</p>
<p>A trial enabling O2 on the hot compositor functions exceeded the 61,440-byte application budget and was reverted. No unverified performance change was published; the current ROM remains byte-identical.</p>'''+details+f'<p>ROM SHA-256: <code>{sha(O/"SFA2.uze")}</code></p>'
(O/'combat-profile-report.html').write_text(doc,encoding='utf-8')
report=dict(passed=True,rom_sha256=sha(O/'SFA2.uze'),screen_lines=118,method='CUzeBox exact executed-instruction cycles; no firmware instrumentation',cases=[{k:v for k,v in c.items() if k not in ('samples','source_lines','functions')} for c in cases],files={p.name:sha(p) for p in (O/'combat-profile-0-baseline.json',O/'combat-profile-12-baseline.json',O/'profile-baseline.elf',O/'profile-baseline.sym')})
(O/'combat-profile-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(dict(report=str(O/'combat-profile-report.html'),rom_sha256=report['rom_sha256'],cases=[dict(title=c['title'],fps=c['fps']) for c in cases]),indent=2))
