"""Publish the command-rule pass only with matching final-build evidence."""
import hashlib,json,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';target=R/'default/SFA2.uze';candidate=O/'SFA2.uze'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
new=sha(candidate);old=sha(target);previous=json.loads((O/'published.json').read_text());assert previous['rom_sha256']==old
checks={}
for name in ('next-special-rendering-checks','command-acquisition-checks','actor-priority-checks','roster-probe-checks','projectile-checks','expanded-performance-checks','archive-checks','package-checks'):
 p=O/(name+'.json');d=json.loads(p.read_text());assert d['passed'] and d['rom_sha256']==new,name;checks[name]=sha(p)
native=[]
for p in O.glob('*checks.json'):
 d=json.loads(p.read_text())
 if 'sha256' in d and 'fifo_display/game.c' in d['sha256']:
  assert d['passed']
  for f,h in d['sha256'].items():assert sha(R/f)==h,(p.name,f)
  native.append(p.name);checks[p.stem]=sha(p)
assert len(native)==30,len(native)
baseline=R/'build/command-recovery-before-edge-fix';scope=json.loads((baseline/'scope.json').read_text())
assert hashlib.sha256(candidate.read_bytes()[61952:]).hexdigest()==scope['archive_sha256']
source=(R/'fifo_display/game.c').read_text().replace('dy<-(int16_t)g.ry||dy>g.ry','dy<-(int16_t)g.ry||dy>=g.ry').replace('dx<-(int16_t)g.rx||(g.flags?dx>g.rx:dx>=g.rx)','dx<-(int16_t)g.rx||dx>=g.rx')
assert source==(baseline/'game.c').read_text()
p=baseline/'next-special-rendering-checks.json';d=json.loads(p.read_text());assert d['passed'] and d['rom_sha256']==scope['rom_sha256'];checks[str(p.relative_to(R))]=sha(p)
release=R/'build/releases';release.mkdir(exist_ok=True)
backup=release/('SFA2-'+old[:12]+'.uze')
if not backup.exists():shutil.copy2(target,backup)
(release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==new
temp.replace(target);assert sha(target)==new
rules=json.loads((R/'build/recovered-combat/command-rules.json').read_text())
manifest=dict(rom_sha256=new,published='default/SFA2.uze',change='Original command-grab geometry/windows, release-charged Bull Horn variants, Hyakki strike/throw follow-ups, victim layering and anchored fall camera',memory=json.loads((O/'memory.json').read_text()),fighters=previous['fighters'],native_suites=len(native),checks_sha256=checks,source_rules_sha256=sha(R/'build/recovered-combat/command-rules.json'),validation_scope='Final executable and archive: 30 native suites; command acquisition in both directions; representative aerial throws; overlap pixels; mirror fights; projectile pixels; performance; archive/package. Broader 3,296-scene throw coverage uses the identical archive before the two aerial far-edge comparisons changed; exact source diff is checked. No claim of a fresh exhaustive character-select run.',limitations=rules['limitations'])
(O/'published.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps(dict(published=str(target),sha256=new,bytes=target.stat().st_size,memory=manifest['memory']),indent=2))
