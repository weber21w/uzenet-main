"""One-time correction of this run's mislabeled SNES capture identities."""
import json,re
from pathlib import Path
R=Path(__file__).resolve().parents[1]
RENAMES={'adon':'rose','rose':'rolento','sakura':'adon','rolento':'sakura'}
pattern=re.compile('|'.join(RENAMES))
def convert(s):return pattern.sub(lambda m:RENAMES[m[0]],s)
marker=R/'build/final-capture-identities-corrected.txt'
if marker.exists():raise SystemExit('Already corrected')
paths=[]
for base in ('build/reference-timing','build/extracted','build/recovered-combat','build','assets'):
 for p in (R/base).iterdir():
  if convert(p.name)!=p.name and (base!='assets' or p.name.endswith('-actions.json')):
   if base=='build' and not p.name.endswith('.txt'):continue
   paths.append(p)
staged=[]
for p in paths:
 temp=p.with_name('_identity_fix_'+p.name);p.rename(temp);staged.append((temp,p.with_name(convert(p.name))))
for temp,dest in staged:temp.rename(dest)
# Rewrite generated provenance and keys, never user sources or the sound catalog.
files=[]
for base in ('build/recovered-combat','build/extracted/adon','build/extracted/rose','build/extracted/sakura','build/extracted/rolento'):
 files.extend((R/base).glob('*.json'))
for p in files:
 old=p.read_text();new=convert(old)
 if old!=new:p.write_text(new)
marker.write_text('Verified using captured original sprite silhouettes and menu portraits.\nAdon=5 Rose=9 Sakura=13 Sodom=6 Rolento=14\n')
