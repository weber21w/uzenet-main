#!/usr/bin/env python3
"""One-time assembly baseline export. Never called by the game build."""
from pathlib import Path
import hashlib,json,shlex,subprocess
ROOT=Path(__file__).resolve().parents[1];BUILD=ROOT/'arcade/game-128k'
out=ROOT/'arcade/asm/runtime';out.mkdir(parents=True,exist_ok=True)
manifest=ROOT/'arcade/asm/provenance.json'
if manifest.exists():raise SystemExit('Assembly sources already exist; refusing to overwrite maintained assembly.')
commands=subprocess.check_output(['make','-B','-n'],cwd=BUILD,text=True)
entries=[]
for line in commands.splitlines():
 if not line.startswith('avr-gcc '):continue
 argv=shlex.split(line)
 if '-c' not in argv:continue
 source=argv[argv.index('-c')+1]
 if not source.endswith('.c'):continue
 name=Path(argv[argv.index('-o')+1]).stem
 dest=out/(name+'.s')
 cmd=[a for a in argv if a not in ('-MMD','-MP')]
 cmd[cmd.index('-c')]='-S';cmd[cmd.index('-o')+1]=str(dest)
 subprocess.run(cmd,cwd=BUILD,check=True,stdout=subprocess.DEVNULL)
 digest=hashlib.sha256((BUILD/source).read_bytes()).hexdigest()
 header=f'/* Compiler-emitted assembly baseline, not a hand optimization.\n * Original source: {source}; SHA256 {digest}.\n * Maintained assembly input for the assembly-only game target.\n */\n'
 dest.write_text(header+dest.read_text())
 entries.append(dict(object=name+'.o',assembly=str(dest.relative_to(ROOT)),original_source=str((BUILD/source).resolve().relative_to(ROOT)),original_source_sha256=digest,export_command=cmd,hand_replacements=[]))
data=dict(origin='Frozen compiler output from iteration123; runtime build never compiles C.',compiler=subprocess.check_output(['avr-gcc','--version'],text=True).splitlines()[0],modules=entries)
manifest.parent.mkdir(parents=True,exist_ok=True);manifest.write_text(json.dumps(data,indent=2)+'\n')
# Save build recipe metadata before switching the target.
all_asm=[]
for line in commands.splitlines():
 if line.startswith('avr-gcc ') and ' -c ' in line:
  a=shlex.split(line)
  if a[a.index('-c')+1].endswith(('.s','.S')):all_asm.append(a)
(ROOT/'arcade/asm/original-assembly-recipes.json').write_text(json.dumps(all_asm,indent=2)+'\n')
print('Exported',len(entries),'compiler baseline assembly modules')
