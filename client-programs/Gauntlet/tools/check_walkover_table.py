"""Guard the compact collision table against unintended legacy changes."""
import json,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
source=(ROOT/'monsters.c').read_text()
bits=list(map(int,re.search(r'pass\[10\] PROGMEM=\{([^}]+)',source)[1].split(',')))
rom=(ROOT/'build/upgrade5175/writer-82da.cpu').read_bytes()
checks=0
for keys in (0,1,10):
 for kind in range(256):
  expected=kind in (1,16,17,74) or 10<=kind<=12 or (kind in (13,14) and keys) or 46<=kind<=53
  if 64<=kind<=70:
   flags=rom[0xbbdc+kind]
   expected=not(flags&1 or ((flags&64) and not keys))
  actual=bool(keys) if kind in (13,14) else kind<80 and bool((bits[kind//8]<<(kind&7))&128)
  assert bool(expected)==actual,(kind,keys)
  checks+=1
(ROOT/'build/walkover-table-audit.json').write_text(json.dumps(dict(passed=True,cases=checks,scope='All byte-valued kinds at zero, one and ten keys: unchanged legacy passability outside equipment; equipment flags from original ROM $bbdc.'),indent=2)+'\n')
print('Passed',checks,'passability cases')
