"""Recover the first observed intro/win scripts from executed SNES state."""
import csv,hashlib,json
from pathlib import Path
R=Path(__file__).resolve().parents[1];result={}
for c,name in ((0,'ryu'),(1,'ken'),(11,'sagat')):
 folder=R/f'build/reference-timing/celebrate-{c}';rows=list(csv.reader((folder/'motion-steps.csv').open()));entry={};wanted=set()
 for kind in ('intro','victory'):
  row=next(r for r in rows if (bytes.fromhex(r[2])[5]==14 if kind=='intro' else bytes.fromhex(r[2])[5:7]==b'\x08\x06'))
  actor=bytes.fromhex(row[2]);address=int.from_bytes(actor[26:28],'little')
  capture=next(f for f in sorted(folder.glob('*.wram')) if int(f.stem)>=int(row[0]));ram=capture.read_bytes();entries=[];p=address
  while True:
   e=list(ram[p:p+4]);entries.append(e);wanted.add(e[2]);p+=4
   if e[1]&128:break
  target=int.from_bytes(ram[p:p+2],'little')+int.from_bytes(actor[246:248],'little')
  entry[kind]=dict(address=address,entries=entries,loop_target=target,source=str(capture.relative_to(R)),source_sha256=hashlib.sha256(ram).hexdigest())
 result[name]=entry
 (R/f'build/presentation-{c}-poses.txt').write_text(' '.join(map(str,sorted(wanted))))
(R/'build/recovered-combat/presentation-source.json').write_text(json.dumps(result,indent=2))
print('Recovered six original scripts; victory variants and full round choreography remain outside this capture.')
