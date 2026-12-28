#!/usr/bin/env python3
"""Inventory linked AVR routines and enforce the assembly-only build contract."""
from pathlib import Path
import argparse,collections,hashlib,json,re,shlex,subprocess
ROOT=Path(__file__).resolve().parents[1];BUILD=ROOT/'arcade/game-128k'
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--elf',type=Path,default=BUILD/'DIGDUG-arcade-128k.elf');args=p.parse_args()
elf=args.elf;manifest=json.loads((ROOT/'arcade/asm/provenance.json').read_text())
modules={d['object']:d for d in manifest['modules']}
hand_owned={(d['object'],r['function']) for d in manifest['modules'] for r in d['hand_replacements']}
for name,digest in (manifest.get('assembly_data_contracts',{})|manifest.get('assembly_header_contracts',{})).items():
 assert hashlib.sha256((ROOT/name).read_bytes()).hexdigest()==digest,('Assembly data/layout contract changed; synchronize the assembly constants and validate before updating provenance',name)
plan=subprocess.check_output(['make','-B','-n'],cwd=BUILD,text=True)
recipes=[]
for line in plan.splitlines():
 if not line.startswith('avr-gcc '):continue
 argv=shlex.split(line)
 if '-c' in argv:
  source=argv[argv.index('-c')+1];assert source.endswith(('.s','.S')),('Non-assembly compile input',source)
  assert '-x' in argv and argv[argv.index('-x')+1] in ('assembler','assembler-with-cpp'),line
  recipes.append(source)
  if argv[argv.index('-x')+1]=='assembler-with-cpp':
   definitions={a[2:].split('=',1)[0]:(a[2:].split('=',1)[1] if '=' in a else '1') for a in argv if a.startswith('-D')}
   assert definitions==manifest['assembly_defines'], 'Assembly ABI/config changed; update maintained assembly and validate before changing defines'
assert recipes
mapping=elf.with_suffix('.map').read_text()
archive_members=re.findall(r'^.*?/(lib[^/]+\.a)\(([^)]+)\)',mapping.split('Discarded input sections',1)[0],re.M)
expected_runtime={'_udivmodqi4.o','_udivmodhi4.o','_udivmodsi4.o','_exit.o','_tablejump2.o','_copy_data.o','_clear_bss.o'}
assert all(lib=='libgcc.a' and obj in expected_runtime for lib,obj in archive_members),('Unreviewed linked runtime helper',archive_members)
m=mapping.split('Linker script and memory map',1)[1]
ranges=[]
pattern=r'^ (\.\S+)(?:\n\s+|\s+)(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s+(\S+\.o)(?:\s|$)'
for sec,addr,size,obj in re.findall(pattern,m,re.M):
 a,n=int(addr,16),int(size,16)
 if a and n:ranges.append((a,a+n,obj,sec))
disasm=subprocess.check_output(['avr-objdump','-d',str(elf)],text=True)
blocks={}
for match in re.finditer(r'^([0-9a-f]+) <([^>]+)>:\n(.*?)(?=^[0-9a-f]+ <|\Z)',disasm,re.M|re.S):
 instructions=re.findall(r'^\s*[0-9a-f]+:\s+(?:[0-9a-f]{2}\s+)+\s*([a-z]+)\s*(.*)',match[3],re.M)
 blocks[int(match[1],16)]=instructions
functions=[]
symbols=subprocess.check_output(['avr-objdump','-t',str(elf)],text=True)
for line in symbols.splitlines():
 cols=line.split()
 if len(cols)!=6 or cols[2]!='F' or cols[3]!='.text':continue
 addr,size=int(cols[0],16),int(cols[4],16);name=cols[5]
 owner=next((obj for lo,hi,obj,sec in ranges if lo<=addr<hi),'runtime-library')
 source=modules.get(owner)
 origin='hand replacement' if (owner,name) in hand_owned else 'compiler baseline' if source else ('hand replacement' if owner in ('draw_enemies.o','enemy_fire.o','rock_access.o') else ('toolchain runtime' if 'libgcc' in owner or owner=='runtime-library' else 'existing assembly'))
 ins=blocks.get(addr,[])
 pushes=sum(op=='push' for op,arg in ins)
 calls=[arg.strip() for op,arg in ins if op in ('call','rcall')]
 div=[s for s in calls if 'divmod' in s]
 # Static triage, not a claimed cycle profile: larger routines, saved-register
 # traffic and division calls merit investigation.
 score=size+pushes*16+len(div)*128
 functions.append(dict(name=name,address=addr,bytes=size,object=owner,origin=origin,
                       saved_register_pushes=pushes,calls=len(calls),division_calls=len(div),
                       backward_branches=sum('.-' in arg for op,arg in ins if op.startswith('br') or op in ('rjmp','jmp')),
                       static_priority_score=score))
totals=collections.Counter()
for f in functions:totals[f['origin']]+=f['bytes']
result=dict(elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),assembly_only=True,assembly_compile_inputs=recipes,
            compiler_baseline_modules=len(modules),toolchain_runtime_members=[f'{a}({b})' for a,b in archive_members],function_count=len(functions),function_bytes_by_origin=dict(totals),
            hand_replacements=[r for mod in manifest['modules'] for r in mod['hand_replacements']],
            functions=sorted(functions,key=lambda f:f['static_priority_score'],reverse=True),
            scope='Static inventory of functions with ELF function annotations; untyped kernel/toolchain labels are outside these counts. Priority score is triage, not measured execution time. Compiler-emitted assembly remains labelled; no C translation unit is compiled by this target.')
out=ROOT/'arcade/asm/audit.json';out.write_text(json.dumps(result,indent=2)+'\n')
queue=['Assembly optimization inventory','===============================',
       'All runtime compile inputs are assembly. Compiler baselines are not hand optimizations.',
       'Static ranking only; measure before and after each replacement.','']
for f in result['functions']:
 queue.append(f"{f['name']:32s} {f['bytes']:5d} bytes  {f['saved_register_pushes']:2d} pushes  {f['division_calls']} division calls  {f['origin']}  ({f['object']})")
(ROOT/'arcade/asm/OPTIMIZATION_QUEUE.txt').write_text('\n'.join(queue)+'\n')
print('Assembly-only audit: PASS;',len(recipes),'assembly inputs;',len(functions),'linked routines;',dict(totals))
