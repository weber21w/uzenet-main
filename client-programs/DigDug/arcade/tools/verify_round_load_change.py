#!/usr/bin/env python3
"""Verify the round-loader optimization changes only one function size and no ROM assets/SRAM."""
import argparse,hashlib,json,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--elf',type=Path,default=ROOT/'arcade/game-128k/DIGDUG-arcade-128k.elf');p.add_argument('--baseline-elf',type=Path,default=ROOT/'arcade/game-128k/DIGDUG-arcade-128k-iter93.elf');a=p.parse_args()
def read(path):
 symbols={}
 for line in subprocess.check_output(['avr-nm','-S',str(path)],text=True).splitlines():
  parts=line.split()
  if len(parts)==4:symbols[parts[3]]=(int(parts[0],16),int(parts[1],16))
  elif len(parts)==3:symbols[parts[2]]=(int(parts[0],16),0)
 types={}
 for line in subprocess.check_output(['avr-readelf','--wide','-s',str(path)],text=True).splitlines():
  v=line.split()
  if len(v)==8 and v[6]!='UND' and v[3] in ('FUNC','OBJECT'):types[v[7]]=v[3]
 with tempfile.TemporaryDirectory() as t:
  raw=Path(t)/'flash.bin';subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(path),str(raw)],check=True);flash=raw.read_bytes()
 return symbols,types,flash
old,ot,prior=read(a.baseline_elf);new,nt,flash=read(a.elf);sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert ot==nt,'Linked symbol types changed'
changed={n:[old[n][1],new[n][1]] for n,t in nt.items() if t=='FUNC' and old[n][1]!=new[n][1]}
assert changed=={'ArcadeLoadNextRound':[old['ArcadeLoadNextRound'][1],old['ArcadeLoadNextRound'][1]+6]},changed
assets=[]
for n,t in nt.items():
 if t=='OBJECT' and new[n][0]<0x800000:
  before,m=old[n];at,k=new[n];assert k==m and flash[at:at+k]==prior[before:before+m],n;assets.append(n)
assert {n:v for n,v in new.items() if 0x800100<=v[0]<0x810000}=={n:v for n,v in old.items() if 0x800100<=v[0]<0x810000}
assert len(flash)-len(prior)==6
result=dict(passed=True,elf_sha256=sha(a.elf),baseline_elf_sha256=sha(a.baseline_elf),changed_function_sizes=changed,function_count=sum(t=='FUNC' for t in nt.values()),flash_objects_unchanged=assets,static_sram_unchanged=True,application_bytes=len(flash),application_bytes_delta=6)
(a.elf.parent/'round-load-layout.json').write_text(json.dumps(result,indent=2)+'\n');print(f'Round-loader change: PASS ({len(assets)} ROM objects and all SRAM symbols unchanged; only ArcadeLoadNextRound grows6 bytes)')
