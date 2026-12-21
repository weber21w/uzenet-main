"""Publish the renderer-only priority patch with explicit scoped validation."""
from pathlib import Path
import hashlib,json,shutil
R=Path('.');O=R/'build/audio-fifo';target=R/'default/SFA2.uze';candidate=O/'SFA2.uze'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
old=sha(target);new=sha(candidate)
previous=json.loads((O/'published.json').read_text())
assert previous['rom_sha256']==old
# All graphics, interaction data, gameplay tables and audio are unchanged.
assert target.read_bytes()[61952:]==candidate.read_bytes()[61952:]
checks={}
for name in ('actor-priority-checks','interaction-rendering-checks','roster-probe-checks','package-checks'):
 p=O/(name+'.json');d=json.loads(p.read_text())
 assert d['passed'] and d['rom_sha256']==new,name
 checks[name]=sha(p)
# Retain the previous native gameplay evidence only if its source is unchanged.
native=0
for p in O.glob('*checks.json'):
 d=json.loads(p.read_text())
 if 'sha256' in d and 'fifo_display/game.c' in d['sha256']:
  assert d['passed']
  for f,h in d['sha256'].items():assert sha(R/f)==h,(p,f)
  native+=1
assert native==29
release=R/'build/releases';release.mkdir(exist_ok=True)
backup=release/('SFA2-'+old[:12]+'.uze')
if not backup.exists():shutil.copy2(target,backup)
baseline=release/('SFA2-'+old[:12]+'.json')
baseline.write_text(json.dumps(previous,indent=2)+'\n')
temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==new
try:temp.replace(target)
except PermissionError:
 shutil.copyfile(temp,target);assert sha(target)==new;temp.unlink()
assert sha(target)==new
manifest=dict(rom_sha256=new,published='default/SFA2.uze',change='Pose-based actor draw order and both-buffer overlap invalidation',memory=json.loads((O/'memory.json').read_text()),fighters=previous['fighters'],native_suites=native,checks_sha256=checks,baseline_validation=str(baseline),baseline_rom_sha256=old,validation_scope='Current ROM: overlapping pose priorities, throw/dizzy/KO rendering, Zangief mirror stress and package. Previous full-suite evidence remains in the baseline manifest; gameplay sources and packed assets are unchanged.',limitations=previous['limitations'])
(O/'published.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps(dict(published=str(target.resolve()),sha256=new,bytes=target.stat().st_size)))
