"""Report shared-register and overlapped-SPI gains against the prior assembly ROM."""
import hashlib,json
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
current=sha(O/'SFA2.uze');evidence={};cases=[];replays=[]
def read(name):
 p=O/name;evidence[name]=sha(p);return json.loads(p.read_text())
standard_before=read('pipeline-performance-baseline-checks.json');standard_after=read('expanded-performance-checks.json')
assert standard_before['passed'] and standard_after['passed'] and standard_after['rom_sha256']==current
for identity,title in ((0,'Ryu vs Ken'),(12,'Dhalsim mirror')):
 before=read(f'scene-deadlines-{identity}-asm.json');after=read(f'scene-deadlines-{identity}-pipeline.json')
 assert before['passed'] and after['passed'] and after['rom_sha256']==current
 assert before['fields']==after['fields']==240 and before['rom_sha256']==standard_before['rom_sha256']
 cases.append(dict(title=title,before={k:before[k] for k in ('rom_sha256','repeated_rasters','scene_ms')},
  after={k:after[k] for k in ('rom_sha256','repeated_rasters','scene_ms','miss_phases')},
  fps=[next(c['render_fps'] for c in d['cases'] if c['identity']==identity) for d in (standard_before,standard_after)]))
 b=read(f'replay-{identity}-asm-checks.json');s=read(f'replay-{identity}-shared-checks.json');a=read(f'replay-{identity}-pipeline-checks.json')
 assert all(d['passed'] for d in (b,s,a)) and a['rom_sha256']==current and b['rom_sha256']==before['rom_sha256']
 for old,middle,new in zip(b['scenes'],s['scenes'],a['scenes']):
  assert old['scene']==middle['scene']==new['scene'] and old['pixels_sha256']==middle['pixels_sha256']==new['pixels_sha256']
  bc,sc,ac=(d['foreground_cycles'] for d in (old,middle,new));assert ac<sc<bc
  for tag,d in zip(('asm','shared','pipeline'),(b,s,a)):
   profile=read(f'combat-profile-replay-{identity}-{old["scene"]}-{tag}.json')
   assert profile['rom_sha256']==d['rom_sha256']
  replays.append(dict(title=title,scene=old['scene'],poses=[new['poses'][0]+256*new['poses'][1],new['poses'][2]+256*new['poses'][3]],
   before_cycles=bc,shared_cycles=sc,after_cycles=ac,saved_percent=(1-ac/bc)*100,shared_saved_percent=(1-sc/bc)*100,
   pipeline_saved_percent=(1-ac/sc)*100,pixels_sha256=new['pixels_sha256']))
assert len(replays)==6
memory=read('memory.json');old_memory=read('pipeline-memory-baseline.json')
unit=read('asm-compositor-checks.json');roster=read('roster-probe-checks.json')
assert unit['passed'] and roster['passed'] and unit['rom_sha256']==roster['rom_sha256']==current
assert unit['background_transfer_counts'] and unit['pipeline_threshold_cases']==300
assert memory['static_sram_bytes']==old_memory['static_sram_bytes']
flash_delta=memory['flash_bytes']-old_memory['flash_bytes']
rows=''.join(f'<tr><td>{c["title"]}</td><td>{c["fps"][0]:.2f} → {c["fps"][1]:.2f}</td><td>{c["before"]["repeated_rasters"]} → {c["after"]["repeated_rasters"]}</td><td>{c["before"]["scene_ms"]["p95"]:.2f} → {c["after"]["scene_ms"]["p95"]:.2f}</td><td>{c["before"]["scene_ms"]["maximum"]:.2f} → {c["after"]["scene_ms"]["maximum"]:.2f}</td></tr>' for c in cases)
fixed=''.join(f'<tr><td>{r["title"]} / {r["scene"]}</td><td>{r["before_cycles"]:,}</td><td>{r["shared_cycles"]:,}</td><td>{r["after_cycles"]:,}</td><td>{r["saved_percent"]:.2f}%</td></tr>' for r in replays)
doc='''<!doctype html><meta charset="utf-8"><title>SFA2 SPI pipeline</title>
<style>body{font:16px system-ui;max-width:1100px;margin:32px auto;padding:0 20px;color:#172737}table{border-collapse:collapse;width:100%;margin:20px 0}td,th{padding:10px;border-bottom:1px solid #ccd5df;text-align:right}td:first-child,th:first-child{text-align:left}code{overflow-wrap:anywhere}</style>
<h1>Shared registers and overlapped SPI reads — 118 visible lines</h1>
<p>Row saves the C caller's registers once and calls SpanCore through an internal convention. Line and scroll offset remain in registers; only a pending second interval needs saving across a disjoint span. The standalone C-ABI Span wrapper remains available for the C Row fallback and is omitted from production by the linker.</p>
<p>Background reads of at least nine bytes now prepare the first actor while the first eight bytes transfer. Fixed calculation blocks replace delay slots with row tests, clipping, bounds lookup, vertical-flip handling and 24-bit graphics address calculation. Early-outs drain the remaining bytes safely. Short reads retain the existing path. Each transfer still observes the raster exclusion window; interrupts remain enabled. No extra SRAM or background bytes are used. Framebuffer writes retain their existing transfer implementation in this pass.</p>
<h2>Live combat</h2><table><tr><th>Workload</th><th>Standard FPS</th><th>Repeated fields / 240</th><th>Scene p95 ms</th><th>Longest scene ms</th></tr>'''+rows+'''</table>
<p>Before is the preceding assembly release. Standard throughput and deadline traces are separate protocols; compare each column within its protocol. Matchups and input schedules are held constant, but faster presentation changes live snapshot batching and sampled poses. A repeated field has no new buffer between consecutive scanout entries. Scene time includes interrupts and waits. The field period remains exactly 476,840 cycles.</p>
<h2>Identical captured late scenes</h2><table><tr><th>Workload / scene</th><th>Before cycles</th><th>Shared registers</th><th>Plus SPI overlap</th><th>Total saved</th></tr>'''+fixed+'''</table>
<p>The same renderer globals and cleared destination are restored before each replay. All framebuffer hashes match. Foreground cycles exclude video/audio/sync ISRs, field waits and SPI boundary guards. They include audio refills, whose count can vary with entry phase and elapsed time. SpanReadPrepared combines calculation and SPI work, so old/new function buckets are not directly equivalent. These six samples and two live traces are not a full-roster worst-case guarantee.</p>
<h2>Validation and memory</h2>'''+f'''<p>Linked-instruction checks pass {unit['guard_cases']:,} guard cases, {unit['span_cases']:,} composition cases and {unit['row_cases']:,} dirty-row cases. The added cases exercise transfer lengths around the nine-byte threshold, clipping, absent actors and vertical flips, and verify exact background read/write byte counts. Live checks cover 360 reference-composed combat scenes, 36 projectile scenes, frontend/announcements, one-line loading, full-height raster cadence and audio/SPI deadlines. The combat probe retained {roster['stack_guard_bytes']} tested stack-guard bytes.</p>
<p>Flash: {memory['flash_bytes']:,} bytes ({memory['application_flash_free']} free), a net change of {flash_delta:+,} bytes. Static SRAM stays at {memory['static_sram_bytes']:,} bytes. Gameplay and ADPCM timing are unchanged; remaining late presentations and hardware behavior still need consideration.</p>
<p>Rebuild with tools/relink_fifo.py. Set SFA2_PIPELINED_BG=0 to measure shared registers without SPI overlap. For the full C reference, set SFA2_ASM_ROW=0 and SFA2_ASM_SPAN=0. Replays use SFA2_PERF_IDS=0,12 and SFA2_REPLAY=pipeline; deadlines use SFA2_TRACE=pipeline. Standard throughput leaves both replay and trace unset.</p><p>ROM SHA-256: <code>{current}</code></p>'''
(O/'pipeline-report.html').write_text(doc,encoding='utf-8')
report=dict(passed=True,rom_sha256=current,previous_rom_sha256=standard_before['rom_sha256'],screen_lines=118,cases=cases,replays=replays,memory=memory,flash_delta=flash_delta,evidence_sha256=evidence)
(O/'pipeline-optimization-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(dict(cases=cases,foreground_saved_percent=[r['saved_percent'] for r in replays],flash_delta=flash_delta,report=str(O/'pipeline-report.html')),indent=2))
