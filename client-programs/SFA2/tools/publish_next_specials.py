"""Publish the captured new-fighter move pass after scoped validation."""
import hashlib,json,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';target=R/'default/SFA2.uze';candidate=O/'SFA2.uze'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
new=sha(candidate);old=sha(target);previous=json.loads((O/'published.json').read_text());assert previous['rom_sha256']==old
checks={}
for name in ('next-special-rendering-checks','roster-probe-checks','projectile-checks','expanded-performance-checks','archive-checks','package-checks'):
 p=O/(name+'.json');d=json.loads(p.read_text());assert d['passed'] and d['rom_sha256']==new,name;checks[name]=sha(p)
native=[]
for p in O.glob('*checks.json'):
 d=json.loads(p.read_text())
 if 'sha256' in d and 'fifo_display/game.c' in d['sha256']:
  assert d['passed']
  for f,h in d['sha256'].items():assert sha(R/f)==h,(p.name,f)
  native.append(p.name);checks[p.stem]=sha(p)
assert len(native)==30,len(native)
baseline=R/'build/next-specials-pre-stack-validation'
provenance=json.loads((baseline/'provenance.json').read_text())
assert provenance['archive_sha256']==hashlib.sha256(candidate.read_bytes()[61952:]).hexdigest()
assert (R/'fifo_display/game.c').read_bytes().replace(b'static __attribute__((noinline)) void SequenceControl(',b'static void SequenceControl(')==(baseline/'game-before-stack-fix.c').read_bytes()
for p in baseline.glob('*checks.json'):
 d=json.loads(p.read_text());assert d['passed'] and d['rom_sha256']==provenance['rom_sha256'];checks[str(p.relative_to(R))]=sha(p)
release=R/'build/releases';release.mkdir(exist_ok=True)
backup=release/('SFA2-'+old[:12]+'.uze')
if not backup.exists():shutil.copy2(target,backup)
(release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==new
try:temp.replace(target)
except PermissionError:
 shutil.copyfile(temp,target);assert sha(target)==new;temp.unlink()
assert sha(target)==new
limitations=[
 'Grab acquisition windows and reach are measured approximations; original acquisition routines are not yet decoded.',
 'Bull Horn variants and Hyakki follow-up branches need additional recovery.',
 'Circular input recognition, landing buffer and air-height adaptation remain provisional.',
 'Strike damage, cancel/juggle and meter rules still share port logic; command-grab damage replays captured cases.',
 'Akuma projectile effects use shared artwork; transient pre-throw victim frames preserve entry pose.',
 'Rendered rate remains below 60 fps in the measured scenes.'
]
manifest=dict(rom_sha256=new,published='default/SFA2.uze',change='Birdie, Akuma and Zangief capture-derived special/super timelines and command throws',memory=json.loads((O/'memory.json').read_text()),fighters=previous['fighters'],native_suites=len(native),checks_sha256=checks,baseline_validation=str(baseline.relative_to(R)),baseline_rom_sha256=provenance['rom_sha256'],validation_scope='Final ROM: native suites, three mirror matches, command supers, projectile pixels/clashes, performance and package. Full selection and broader throw pixel coverage use the identical archive before the single noinline stack fix.',limitations=limitations)
(O/'published.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps(dict(published=str(target),sha256=new,bytes=target.stat().st_size,memory=manifest['memory']),indent=2))
