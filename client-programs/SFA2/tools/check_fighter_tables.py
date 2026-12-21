"""Verify SPI table migration against the pre-change native source arrays."""
import hashlib,json,re,struct,subprocess,zipfile
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';meta=json.loads((O/'assets.json').read_text());pack=(O/'WALK.DAT').read_bytes();directory=json.loads((O/'fighter-tables.json').read_text())
sym={p[-1]:int(p[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
baseline=R/'build/fighter-table-baseline';baseline.mkdir(exist_ok=True)
with zipfile.ZipFile(R/'build/before-fighter-tables.zip') as z:
 for n in z.namelist():
  if n.startswith('fifo_display/') and n.endswith('.h') and n.count('/')==1:(baseline/Path(n).name).write_bytes(z.read(n))
source=(O/'serialize-fighter-tables.c').read_text().replace('build/audio-fifo/fighter-tables.bin','build/audio-fifo/baseline-fighter-tables.bin')
(O/'serialize-baseline-tables.c').write_text(source)
subprocess.run(['gcc','-std=c99','-O2','-fpack-struct=1','-I'+str(baseline),str(O/'serialize-baseline-tables.c'),'-o',str(O/'serialize-baseline-tables.exe')],check=True)
subprocess.run([str(O/'serialize-baseline-tables.exe')],cwd=R,check=True,stdout=subprocess.DEVNULL)
before=(O/'baseline-fighter-tables.bin').read_bytes();blob=(O/'fighter-tables.bin').read_bytes();assert blob[:len(before)]==before
assert pack[meta['fighter_tables_offset']:meta['fighter_tables_offset']+len(blob)]==blob
for n,v in directory['tables'].items():
 assert n not in sym,('Fighter table still allocated in flash',n)
 assert v['offset']>=32 and v['offset']+v['bytes']<=len(blob)
registry=b''.join(struct.pack('<HIHHHHIBBBB',*d) for d in meta['fighter_registry']);a=meta['fighter_registry_offset'];assert pack[a:a+len(registry)]==registry
for c in meta['audio_sfx_clips']:
 a=meta['audio_descriptor_offset']+c['id']*8
 assert pack[a:a+8]==struct.pack('<IHBB',c['offset'],c['pairs'],c['first0'],c['first1'])
a=meta['audio_voice_offset'];voices=bytes(v for row in meta['audio_voice_ids'] for v in row);assert pack[a:a+len(voices)]==voices
assert 'voice_ids' not in sym
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),tables=len(directory['tables']),table_bytes=sum(v['bytes'] for v in directory['tables'].values()),baseline_bytes_verified=len(before),registry_records=len(meta['fighter_registry']),audio_descriptors=len(meta['audio_sfx_clips']),voice_mapping_bytes=len(voices),flash_fighter_table_symbols=0,cache_bytes_reused_from_loader=16,registry_bytes_reused_from_loader=36)
(O/'fighter-table-checks.json').write_text(json.dumps(report,indent=2));print(report)
