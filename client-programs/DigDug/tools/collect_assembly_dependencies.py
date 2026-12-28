#!/usr/bin/env python3
"""Record the active assembly dependency graph without compiling runtime code."""
from pathlib import Path
import hashlib,json,shlex,subprocess,re
ROOT=Path(__file__).resolve().parents[1];BUILD=ROOT/'arcade/game-128k'
plan=subprocess.check_output(['make','-B','-n'],cwd=BUILD,text=True)
files=set();recipes=[]
for row in plan.splitlines():
 if not row.startswith('avr-gcc '):continue
 args=shlex.split(row)
 if '-c' not in args:continue
 source=args[args.index('-c')+1];files.add((BUILD/source).resolve())
 if args[args.index('-x')+1]!='assembler-with-cpp':continue
 cmd=args[:]
 del cmd[cmd.index('-o'):cmd.index('-o')+2]
 cmd[cmd.index('-c')]='-M'
 result=subprocess.check_output(cmd,cwd=BUILD,text=True).replace('\\\n',' ')
 for token in shlex.split(result.split(':',1)[1]):
  p=(BUILD/token).resolve()
  if p.is_relative_to(ROOT) and p.is_file():files.add(p)
 recipes.append(cmd)
# GNU assembler .include is resolved by the assembler, not the CPP -M pass.
pending=list(files)
while pending:
 source=pending.pop()
 if source.suffix not in ('.s','.S'):continue
 for name in re.findall(r'^\s*\.include\s+"([^"]+)"',source.read_text(),re.M):
  target=(BUILD/name).resolve()
  if not target.is_file():target=(source.parent/name).resolve()
  assert target.is_file(),('Missing assembly include',source,name)
  if target.is_relative_to(ROOT) and target not in files:files.add(target);pending.append(target)
relative=sorted(str(p.relative_to(ROOT)) for p in files)
data=dict(files=relative,header_hashes={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files if p.suffix=='.h'},
          scope='Preprocessor dependencies for assembler inputs only; no C translation unit is compiled.')
(ROOT/'arcade/asm/dependencies.json').write_text(json.dumps(data,indent=2)+'\n')
p=ROOT/'arcade/asm/provenance.json';manifest=json.loads(p.read_text())
manifest['assembly_header_contracts']=data['header_hashes'];p.write_text(json.dumps(manifest,indent=2)+'\n')
print('Assembly dependency inventory:',len(files),'project inputs;',len(data['header_hashes']),'pinned headers')
