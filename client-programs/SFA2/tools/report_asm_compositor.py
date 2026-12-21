"""Compare the assembly renderer with the preceding packed-byte C release."""
import hashlib,json
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
current=sha(O/'SFA2.uze');evidence={};cases=[];replays=[]
def read(name):
 p=O/name;evidence[name]=sha(p);return json.loads(p.read_text())
standard_before=read('asm-performance-baseline-checks.json')
standard_after=read('expanded-performance-checks.json')
assert standard_before['passed'] and standard_after['passed'] and standard_after['rom_sha256']==current
for identity,title in ((0,'Ryu vs Ken'),(12,'Dhalsim mirror')):
 before=read(f'scene-deadlines-{identity}-tail.json');after=read(f'scene-deadlines-{identity}-asm.json')
 assert before['passed'] and after['passed'] and after['rom_sha256']==current
 assert before['fields']==after['fields']==240 and before['rom_sha256']==standard_before['rom_sha256']
 cases.append(dict(title=title,before={k:before[k] for k in ('rom_sha256','repeated_rasters','scene_ms')},
  after={k:after[k] for k in ('rom_sha256','repeated_rasters','scene_ms','miss_phases')},
  fps=[next(c['render_fps'] for c in d['cases'] if c['identity']==identity) for d in (standard_before,standard_after)]))
 b=read(f'replay-{identity}-packed-o2-checks.json');a=read(f'replay-{identity}-asm-checks.json')
 assert b['passed'] and a['passed'] and a['rom_sha256']==current and b['rom_sha256']==before['rom_sha256']
 for old,new in zip(b['scenes'],a['scenes']):
  assert old['scene']==new['scene'] and old['pixels_sha256']==new['pixels_sha256']
  assert new['foreground_cycles']<old['foreground_cycles']
  functions=[];spi=[]
  for tag in ('packed-o2','asm'):
   p=read(f'combat-profile-replay-{identity}-{old["scene"]}-{tag}.json')
   functions.append({x['name']:x['cycles'] for x in p['functions']})
   spi.append(next(x['cycles'] for x in p['buckets'] if x['name']=='SPI transfers'))
  # SPI counters also include audio refills; entry phase and scene duration
  # change how many of those occur. Do not treat them as graphics-byte counts.
  replays.append(dict(title=title,scene=old['scene'],poses=[new['poses'][0]+256*new['poses'][1],new['poses'][2]+256*new['poses'][3]],
   before_cycles=old['foreground_cycles'],after_cycles=new['foreground_cycles'],
   saved_percent=(1-new['foreground_cycles']/old['foreground_cycles'])*100,
   spi_cycles=spi,functions=functions,pixels_sha256=new['pixels_sha256']))
assert len(replays)==6
memory=read('memory.json');unit=read('asm-compositor-checks.json');roster=read('roster-probe-checks.json')
assert unit['passed'] and roster['passed'] and unit['rom_sha256']==roster['rom_sha256']==current
rows=''.join(f'<tr><td>{c["title"]}</td><td>{c["fps"][0]:.2f} → {c["fps"][1]:.2f}</td><td>{c["before"]["repeated_rasters"]} → {c["after"]["repeated_rasters"]}</td><td>{c["before"]["scene_ms"]["p95"]:.2f} → {c["after"]["scene_ms"]["p95"]:.2f}</td><td>{c["before"]["scene_ms"]["maximum"]:.2f} → {c["after"]["scene_ms"]["maximum"]:.2f}</td></tr>' for c in cases)
fixed=''.join(f'<tr><td>{r["title"]} / {r["scene"]}</td><td>{r["poses"]}</td><td>{r["before_cycles"]:,} → {r["after_cycles"]:,}</td><td>{r["saved_percent"]:.2f}%</td></tr>' for r in replays)
doc='''<!doctype html><meta charset="utf-8"><title>SFA2 assembly compositor</title>
<style>body{font:16px system-ui;max-width:1100px;margin:32px auto;padding:0 20px;color:#172737}table{border-collapse:collapse;width:100%;margin:20px 0}td,th{padding:10px;border-bottom:1px solid #ccd5df;text-align:right}td:first-child,th:first-child{text-align:left}code{overflow-wrap:anywhere}</style>
<h1>Assembly Row and Span — 118 visible lines</h1>
<p>Handwritten AVR Row and Span keep packed-byte clipping, dirty bounds and three-byte SPI addresses in registers. GraphicsRead/Write/Blit use a byte-count-specific bus guard and avoid the generic C wrapper stack frames. Every transaction still checks the raster exclusion window; interrupts remain enabled. Audio mixing, gameplay and graphics data are unchanged.</p>
<h2>Live combat</h2><table><tr><th>Workload</th><th>Standard FPS</th><th>Repeated fields / 240</th><th>Scene p95 ms</th><th>Longest scene ms</th></tr>'''+rows+'''</table>
<p>Before is the preceding published C renderer. Standard throughput and deadline traces are separate protocols; compare each column only within its protocol. Both use the same ordered matchups and right/down inputs. Faster presentation changes snapshot batching and can change the live poses sampled. A repeated field means no new buffer was presented between consecutive scanout entries. Scene elapsed time includes interrupts and waits; field cadence remains exactly 476,840 cycles.</p>
<h2>Identical captured late scenes</h2><table><tr><th>Workload / scene</th><th>Pose IDs</th><th>Foreground cycles</th><th>Saved</th></tr>'''+fixed+'''</table>
<p>Restore the same named renderer globals and clear the destination framebuffer, then execute Row through Present. All six framebuffer hashes match. Foreground counts exclude video/audio/sync ISRs, field waits and both old/new SPI guard functions. They include foreground audio refills, whose count can vary with scene duration and raster entry phase. Shared SPI counters therefore also vary slightly despite unchanged graphics-transfer rules. Replay elapsed time is not compared because raster entry phases differ. These samples do not establish a full-roster worst-case bound.</p>
<h2>Verification and remaining bottleneck</h2>'''+f'''<p>The linked-instruction checker passed {unit['guard_cases']:,} SPI guard cases, {unit['span_cases']:,} pixel-composition cases and {unit['row_cases']:,} dirty-row cases. It checks ABI preservation, SPI clock spacing, bank carries, flipped art, clipped banners, buffer history and merged/separate spans. Live checks compare 360 combat scenes and 36 projectile scenes against the reference compositor, and cover frontend/announcements, one-line loading, full-height raster cadence and audio/SPI deadlines. The combat probe retained all {roster['stack_guard_bytes']} tested stack-guard bytes.</p>
<p>Flash: {memory['flash_bytes']:,} bytes ({memory['application_flash_free']} free), a 642-byte saving. Static SRAM: {memory['static_sram_bytes']:,} bytes, unchanged. Raw SPI transfers still consume over half the foreground work in these heavy snapshots. Further assembly conversion should follow measured setup/call costs; reducing transfer volume offers the larger opportunity. The existing SPI byte loops and nibble blitter are already assembly.</p>
<p>C reference paths remain available using SFA2_ASM_ROW=0 and SFA2_ASM_SPAN=0. The production defaults enable both for the 128-row playable asset layout.</p><p>ROM SHA-256: <code>{current}</code></p>'''
(O/'asm-compositor-report.html').write_text(doc,encoding='utf-8')
report=dict(passed=True,rom_sha256=current,screen_lines=118,cases=cases,replays=replays,memory=memory,evidence_sha256=evidence)
(O/'asm-optimization-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(dict(cases=cases,foreground_saved_percent=[r['saved_percent'] for r in replays],report=str(O/'asm-compositor-report.html')),indent=2))
