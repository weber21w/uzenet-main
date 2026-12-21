"""Validate super impact math against executed SNES damage dispatches."""
import csv,hashlib,json
from pathlib import Path
from export_special_impacts import attack,impact,damage,word
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/recovered-combat'
vectors=[];proof={}
for name in ('ryu','ken'):
 folder=ROOT/f'build/reference-timing/supers-{name}'
 stages={}
 for row in csv.reader((folder/'impact-code.csv').open()):stages.setdefault(int(row[0]),{})[row[1]]=row
 paths=[folder/'impact-code.csv']
 for path in sorted(folder.glob('*-c0a646.wram')):
  tick=int(path.name[:6])
  if tick not in stages:continue
  s=stages[tick];ram=path.read_bytes();raw=attack(ram);v=impact(raw)
  if 'c0a917' not in s:continue
  a=word(ram,0x28);b=word(ram,0x14)
  if a!=0x700:continue # Projectile-specific damage path is a separate recovery task.
  guard=ram[b+0x43]==255
  r1=int(s['c0a6d4'][5])&31;r2=int(s['c0a876'][5])&31 if 'c0a876' in s else 0
  ahp=word(ram,a+62);hp=word(ram,b+62);combo=ram[b+0x4f]
  want=hp-int(s['c0a917'][5]);actual=damage(v,ahp,hp,combo,r1,r2,guard)
  assert want==actual,(name,tick,want,actual,v)
  assert v[3]==ram[a+0x2e]==ram[b+0x2e]
  vectors.append(v[:8]+[v[12]]+v[8:12]+[ahp,hp,combo,r1,r2,int(guard),want])
  paths.append(path)
 for p in paths:proof[str(p.relative_to(ROOT))]=hashlib.sha256(p.read_bytes()).hexdigest()
assert vectors
(OUT/'super-impact-vectors.txt').write_text(''.join(' '.join(map(str,v))+'\n' for v in vectors))
(OUT/'super-impact-recovery.json').write_text(json.dumps(dict(passed=True,source_damage_dispatches=len(vectors),scope='Melee super damage dispatches only; projectile-specific damage scaling excluded.',source_sha256=proof),indent=2)+'\n')
print('Verified executed SNES super damage and hitstop dispatches:',len(vectors))
