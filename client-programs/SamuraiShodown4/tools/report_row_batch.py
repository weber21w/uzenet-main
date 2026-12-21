"""Record identical-scene savings, live deadlines, and third-channel feasibility."""
import hashlib,html,json
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';evidence={}
def read(name):
 p=O/name;evidence[name]=hashlib.sha256(p.read_bytes()).hexdigest();return json.loads(p.read_text())
old=read('batch-baseline-published.json');before=read('batch-baseline-performance-checks.json');after=read('expanded-performance-checks.json')
rom=after['rom_sha256'];assert before['rom_sha256']==old['rom_sha256']
cases=[];replays=[]
for i,label in ((0,'Ryu / Ken'),(12,'Dhalsim mirror')):
 b=read(f'scene-deadlines-{i}-deferral.json');a=read(f'scene-deadlines-{i}-batch.json')
 assert b['rom_sha256']==old['rom_sha256'] and a['rom_sha256']==rom
 cases.append(dict(identity=i,label=label,before_fps=next(c['render_fps'] for c in before['cases'] if c['identity']==i),
  after_fps=next(c['render_fps'] for c in after['cases'] if c['identity']==i),
  before_repeats=b['repeated_rasters'],after_repeats=a['repeated_rasters'],fields=a['fields'],before_scene_ms=b['scene_ms'],after_scene_ms=a['scene_ms']))
 b=read(f'replay-{i}-batch-before-checks.json');a=read(f'replay-{i}-batch-checks.json')
 assert b['rom_sha256']==old['rom_sha256'] and a['rom_sha256']==rom
 for x,y in zip(b['scenes'],a['scenes']):
  assert x['scene']==y['scene'] and x['pixels_sha256']==y['pixels_sha256']
  replays.append(dict(identity=i,scene=x['scene'],before_cycles=x['foreground_cycles'],after_cycles=y['foreground_cycles'],saved_percent=100*(1-y['foreground_cycles']/x['foreground_cycles']),pixels_sha256=y['pixels_sha256']))
mixer=read('mixer-budget-checks.json');assert mixer['passed'] and mixer['rom_sha256']==rom
memory=read('memory.json');roster=read('roster-probe-checks.json');assert roster['passed'] and roster['rom_sha256']==rom
report=dict(passed=True,rom_sha256=rom,previous_rom_sha256=old['rom_sha256'],cases=cases,replays=replays,mixer=mixer,
 memory=memory,flash_delta=memory['flash_bytes']-old['memory']['flash_bytes'],sram_delta=memory['static_sram_bytes']-old['memory']['static_sram_bytes'],
 stack_guard_bytes=roster['stack_guard_bytes'],evidence_sha256=evidence,
 implementation='Rows saves the C ABI registers once per blanking batch, calls RowCore repeatedly, and returns at the original TimeForRow boundary or scene completion. Each SPI transfer retains its independent guard. Loading retains the single-row wrapper. Three mixer seek paths share the existing decoder body with adjusted padding: 67+7 replaces 60+14 cycles.',
 limitations=['Live traces and standard throughput are different protocols; live snapshot histories can change with scheduling.',
  'Six frozen scenes compare identical starting data and pixel hashes at public C-ABI renderer entries. Foreground cycles exclude ISR/field/bus waits and include phase-dependent audio refills.',
  'Zero repeats in these 480 traced fields is not a full-roster or real-hardware 60 FPS guarantee.',
  'The third audio channel is a feasibility design only, not enabled in the published ROM. Its proposed 16-line scheduler still needs exact per-path timing, mixer clipping/headroom, stack and flash validation.'])
(O/'row-batch-checks.json').write_text(json.dumps(report,indent=2))
table=''.join(f'<tr><td>{c["label"]}</td><td>{c["before_fps"]:.2f} → {c["after_fps"]:.2f}</td><td>{c["before_repeats"]} → {c["after_repeats"]}</td><td>{c["before_scene_ms"]["maximum"]:.2f} → {c["after_scene_ms"]["maximum"]:.2f} ms</td></tr>' for c in cases)
rtable=''.join(f'<tr><td>{x["identity"]} / {x["scene"]}</td><td>{x["before_cycles"]:,}</td><td>{x["after_cycles"]:,}</td><td>{x["saved_percent"]:.2f}%</td></tr>' for x in replays)
page=f'''<!doctype html><meta charset="utf-8"><title>SFA2 row batches and audio budget</title>
<style>body{{font:17px/1.55 system-ui;max-width:1000px;margin:48px auto;padding:0 24px;color:#17212b}}table{{border-collapse:collapse;width:100%}}td,th{{padding:10px;border-bottom:1px solid #ccc;text-align:left}}code{{background:#eee;padding:2px 5px}}</style>
<h1>Less work in the slow renderer scenes</h1><p>{html.escape(report['implementation'])}</p>
<table><tr><th>Sample</th><th>Standard FPS</th><th>Repeated fields / 240</th><th>Longest traced scene</th></tr>{table}</table>
<p>All 118 lines retained. Longest scene durations include interrupts and waits; live traces do not replay identical simulation histories.</p>
<h2>Identical frozen scenes</h2><table><tr><th>Fighter / scene</th><th>Before cycles</th><th>After cycles</th><th>Foreground saving</th></tr>{rtable}</table>
<p>Every pixel hash matches. Flash {memory['flash_bytes']:,} bytes ({report['flash_delta']:+} net, {memory['application_flash_free']} free); static SRAM unchanged at {memory['static_sram_bytes']:,} bytes. All {report['stack_guard_bytes']} combat stack-guard bytes retained.</p>
<h2>A second 2-bit SFX/voice channel alongside music</h2><p>A plausible design uses a 16-line scheduler, another 128-byte compressed ring, and eight decoded samples of lookahead. Reuse the existing 512-byte 2-bit LUT. Estimated added SRAM is 144–160 bytes, before linker alignment; exact stack and layout tests are still required.</p>
<p>At the asset rate of 15,180 Hz, the new channel consumes 3,795 compressed bytes/second. A 126-byte usable ring covers 33.20 ms; a 62-byte usable ring covers only 16.34 ms. Increasing the buffer or scheduler length redistributes work but does not eliminate decoding: estimate at least 32 cycles/sample with packed data in SRAM, plus mixing and state handling.</p>
<p>The current routine passes {mixer['cases']:,} linked timing/sample vectors, retaining a 224-cycle body (228 including its caller CALL). Sharing duplicated decode code saves 300 flash bytes with the same sample output. A third channel requires replacing legacy seek/read staging, removing UART padding, and scheduling decode/control work ahead of output while preserving every HSync edge.</p>
<ul>{''.join('<li>'+html.escape(x)+'</li>' for x in report['limitations'])}</ul><p>ROM <code>{rom}</code></p>'''
(O/'row-batch-report.html').write_text(page,encoding='utf-8')
print(json.dumps({k:v for k,v in report.items() if k not in ('mixer','evidence_sha256')},indent=2))
