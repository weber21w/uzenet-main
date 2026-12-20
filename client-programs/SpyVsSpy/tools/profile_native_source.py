#!/usr/bin/env python3
"""Attribute source and composition instruction clocks using linked object ranges.

Counts are exclusive executed-instruction costs, including intervening physical
interrupts and polling. They are not inclusive routine costs or hardware proof.
"""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed


def main(a):
 elf=ROOT/'default/SpyLive13.elf';uze=elf.with_suffix('.uze');linkmap=elf.with_suffix('.map');directory=ROOT/'data/tests/native-source-profile'
 sy={p[2]:int(p[0],16) for l in subprocess.check_output([a.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=l.split())==3}
 paths=[elf,uze,linkmap,Path(__file__).resolve()];inputs={str(p.relative_to(ROOT)):sha256(p.read_bytes()).hexdigest() for p in paths}
 mapping=linkmap.read_text().split('Linker script and memory map',1)[1]
 ranges=[(int(start,16)//2,(int(start,16)+int(size,16))//2,Path(obj).stem,section) for section,start,size,obj in re.findall(r'^\s+(\.text(?:\.[\w.$]+)?)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(obj-live-mode13/\S+\.o)',mapping,re.M) if int(size,16)]
 assert len(ranges)>30
 # STABS source lines retain original-site attribution without modifying code.
 source=(ROOT/'data/native/timed-mode13/world.S').read_text().splitlines()
 import bisect
 markers=[(i+1,int(m[1],16)) for i,line in enumerate(source) if (m:=re.match(r'\.Lcw_([0-9a-f]{4}):',line))]
 marker_lines=[i for i,pc in markers];site_addresses={};active=False
 end_line=next(i+1 for i,x in enumerate(source) if x=='.Lcw_parameter:')
 for line in subprocess.check_output([a.avr_prefix+'objdump','-G',str(elf)],text=True).splitlines():
  if ' SOL ' in line:active='timed-mode13/world.S' in line
  if active and (m:=re.match(r'\s*\d+\s+SLINE\s+\d+\s+(\d+)\s+([0-9a-f]+)',line)):
   number=int(m[1]);j=bisect.bisect_right(marker_lines,number)-1
   if j>=0 and number<end_line:
    site_addresses.setdefault(markers[j][1],int(m[2],16)//2)
 assert len(site_addresses)==8819,len(site_addresses)
 reports=[]
 with WorkEmulator(a.emulator,uze,directory/'emulator',filename='SpyVsSpy.uze') as emu:
  def stop(n):
   emu.command(f'RUN_TO {sy[n]//2}');emu.wait();r=emu.command('READ_REGS');assert r['pc']==sy[n]//2,('stop',n,r);return r['cycle']
  def start():emu.command('PROFILE CLEAR');emu.command('PROFILE ON');return emu.command('READ_REGS')['cycle']
  def count():
   emu.command('PROFILE OFF');objects=Counter();sections=Counter();samples={}
   for lo in range(0,32768,64):
    for sample in emu.command(f'READ_PROFILE {lo} 64')['samples']:
     if not sample['hits']:continue
     samples[sample['pc']]=sample['hits']
     match=next(((obj,section) for low,high,obj,section in ranges if low<=sample['pc']<high),('<crt/other>','<crt/other>'))
     objects[match[0]]+=sample['cycles'];sections[match[1]]+=sample['cycles']
   return dict(objects=objects,sections=sections.most_common(20),source_site_hits={str(pc):samples.get(address,0) for pc,address in site_addresses.items() if samples.get(address,0)})
  stop('main');emu.command('SD_RESET');emu.command(f"BREAK SET {sy['spy_live_failed']//2}");stop('spy_live_published')
  for i in range(3):
   emu.command(f'SET_INPUT 0 {0 if i==0 else 128} 1000000');emu.command(f'SET_INPUT 1 {0 if i==0 else 64} 1000000')
   before=start();emu.command('STEP_INTO');emu.wait();present=stop('spy_live_present');source=count()
   start();published=stop('spy_live_published');render=count()
   reports.append(dict(index=i,source_wall_cycles=present-before,render_wall_cycles=published-present,source=source,render=render))
   print('PASS: profile interval',i,'source',present-before,'render',published-present,flush=True)
 for p,digest in inputs.items():assert sha256((ROOT/p).read_bytes()).hexdigest()==digest,p
 write_if_changed(directory/'report.json',json.dumps(dict(passed=True,scope=__doc__,sources=inputs,emulator_sha256=sha256(Path(a.emulator).read_bytes()).hexdigest(),reports=reports),indent=2)+'\n')

if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
