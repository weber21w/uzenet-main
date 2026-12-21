"""Verify the ROM's KO slowdown counter against executed scheduler snapshots."""
import hashlib,json,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/recovered-combat'
rom=ROOT/'assets/Street Fighter Alpha 2 (USA).sfc';raw=rom.read_bytes()
assert raw[0x3030:0x303d]==bytes.fromhex('a95a8d9c1ba9038d9d1b8d9e1b')
cases=[];proof={str(rom.relative_to(ROOT)):hashlib.sha256(raw).hexdigest()}
for name in ('ryu','ken'):
 p=ROOT/f'build/reference-timing/round-end-{name}/round-steps.bin';d=p.read_bytes();rows=[]
 for off in range(0,len(d)-8195,8196):
  t=struct.unpack_from('<I',d,off)[0];r=d[off+4:off+8196]
  if r[0x1b9c]:rows.append((t,r[0x1b9c],r[0x1b9d],r[0x1b9e],r[0x72e],r[0x9ae]))
 assert [r[1] for r in rows]==list(range(89,0,-1))
 assert all(r[2:4]==(3,3) for r in rows)
 gaps=[b[0]-a[0] for a,b in zip(rows,rows[1:])]
 assert all(g==3 or g>=3 for g in gaps)
 cases.append(dict(attacker=name,slow_updates=len(rows),first_update=rows[0][0],last_update=rows[-1][0],ordinary_gap=3,additional_stalled_fields=sum(g-3 for g in gaps),initial_hitstop=rows[0][4:]))
 proof[str(p.relative_to(ROOT))]=hashlib.sha256(d).hexdigest()
report=dict(passed=True,slow_counter=90,passes_per_update=3,cases=cases,source_sha256=proof,limitations=['The captured 57-field interruption is not imposed on the port; it may include streaming/presentation stalls.','Post-slowdown round transition and victory celebration timing remain provisional.'])
(OUT/'round-end-recovery.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
