"""Regenerate recovery artifacts, run independent C replay and retain evidence."""
import hashlib
import json
import subprocess
import sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/recovered-combat/reactions'
subprocess.run([sys.executable,'tools/export_reactions.py'],cwd=ROOT,check=True)
exe=ROOT/'build/test_reaction_physics.exe'
subprocess.run(['gcc','-std=c99','-Wall','-Wextra','-Werror','-O2',
                'tools/test_reaction_physics.c','-o',str(exe)],cwd=ROOT,check=True)
run=subprocess.run([str(exe)],cwd=ROOT,check=True,text=True,capture_output=True)
data=json.loads((OUT/'reactions.json').read_text())
paths=['tools/capture.cpp','tools/graphics.py','tools/export_reactions.py','tools/reaction_physics.h',
       'tools/test_reaction_physics.c','tools/check_reactions.py',
       'build/recovered-combat/reactions/reactions.json',
       'build/recovered-combat/reactions/physics-vectors.txt']
paths += [str(p.relative_to(ROOT)) for p in OUT.glob('*-source-pose-*.png')
          if any(p.name==v['image'] for d in data['fighters'].values() for v in d['poses'].values())]
report=dict(passed=True,production_integrated=False,checks=data['checks'],
            output=run.stdout.strip(),sha256={p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in paths})
(OUT/'checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(run.stdout,end='')
