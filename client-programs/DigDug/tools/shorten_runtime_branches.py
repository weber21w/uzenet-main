#!/usr/bin/env python3
"""Replace reachable long branches in software assembly, never timed kernel code."""
from pathlib import Path
import argparse,hashlib,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];BUILD=ROOT/'arcade/game-128k'
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--elf',type=Path,default=BUILD/'DIGDUG-arcade-128k.elf');p.add_argument('--check-only',action='store_true',help='report further candidates without changing assembly');args=p.parse_args()
elf=args.elf
disasm=subprocess.check_output(['avr-objdump','-d',str(elf)],text=True)
blocks={}
for m in re.finditer(r'^([0-9a-f]+) <([^>]+)>:\n(.*?)(?=^[0-9a-f]+ <|\Z)',disasm,re.M|re.S):
 branches=[]
 for row in m[3].splitlines():
  v=re.match(r'\s*([0-9a-f]+):\s+(?:[0-9a-f]{2}\s+)+\s*(call|jmp)\s+0x([0-9a-f]+)',row)
  if v:branches.append((int(v[1],16),v[2],int(v[3],16)))
 blocks.setdefault(m[2],[]).append(branches)
changes=[]
for file in sorted((ROOT/'arcade/asm/runtime').glob('*.s')):
 if file.stem in ('core','video'):continue
 lines=file.read_text().splitlines();function=None;branch=0
 for i,line in enumerate(lines):
  label=re.match(r'^([A-Za-z_]\w*):$',line)
  if label:function=label[1];branch=0
  ins=re.match(r'^(\s*)(call|jmp)\s+(\S+)\s*$',line)
  if not ins or function not in blocks or len(blocks[function])!=1:continue
  actual=blocks[function][0]
  assert branch<len(actual),(file,function,line)
  address,op,target=actual[branch];branch+=1
  assert op==ins[2],(file,function,line,op)
  if abs(target-(address+4))>3800:continue
  relative='rcall' if op=='call' else 'rjmp'
  lines[i]=ins[1]+relative+' '+ins[3]
  changes.append(dict(source=str(file.relative_to(ROOT)),function=function,line=i+1,
                      old=op,new=relative,old_instruction_address=address,old_target_address=target))
 if changes and not args.check_only:file.write_text('\n'.join(lines)+'\n')
result=dict(baseline_elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),
            replacements=changes,excluded=['runtime/core.s','runtime/video.s','all hand-written timed video/audio/kernel assembly'],
            safety='Only software routines within3800 bytes in the linked baseline. The assembler/linker reject future range overflow; do not use global --relax on timed kernel code.')
if args.check_only:
 for change in changes:print(change['source'],change['function'],change['line'],change['old_target_address']-change['old_instruction_address'])
if not args.check_only:
 ledger=ROOT/'arcade/asm/short-branches.json'
 if ledger.exists():
  previous=json.loads(ledger.read_text())
  result['passes']=previous.get('passes',[{'baseline_elf_sha256':previous['baseline_elf_sha256'],'count':len(previous['replacements'])}])+[{'baseline_elf_sha256':result['baseline_elf_sha256'],'count':len(changes)}]
  result['replacements']=previous['replacements']+changes
  result['baseline_elf_sha256']=previous['baseline_elf_sha256']
 ledger.write_text(json.dumps(result,indent=2)+'\n')
print('Short software branches:',len(changes),'instructions;',len(changes)*2,'code bytes and one cycle/invocation each')
