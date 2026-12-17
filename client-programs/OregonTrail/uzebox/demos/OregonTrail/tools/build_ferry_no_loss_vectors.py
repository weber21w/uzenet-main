#!/usr/bin/env python3
"""Execute original50120 loss/zero-loss branch with labeled synthetic inputs."""
import argparse,hashlib,json,sys,zipfile,csv
from pathlib import Path
from analyze_reference_tas import variables
from applesoft_float import encode,decode
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--py65-root',required=True,type=Path);args=ap.parse_args();sys.path.insert(0,str(args.py65_root));from py65.devices.mpu6502 import MPU
 folder=ROOT/'tests/build/tas-replay/river89-ferry-break-loose';manifest=json.loads((folder/'replay_manifest.json').read_text());assert not manifest['core_modified'];assert hashlib.sha256((folder/'snapshots.zip').read_bytes()).hexdigest()==manifest['capture_files']['snapshots.zip']
 row=next(r for r in csv.DictReader((folder/'river.tsv').open(),delimiter='\t')if r['line']=='50115')
 with zipfile.ZipFile(folder/'snapshots.zip')as z:raw=z.read('river/'+row['tag']+'.bin')
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();assert hashlib.sha256(rom).hexdigest()=='aab38a03ca8deabbb2f868733148c2efd6f655a59cd9c5d058ef3e0b7aa86a1a'
 base=bytearray(raw);start=int.from_bytes(base[0x69:0x6b],'little');arrays=int.from_bytes(base[0x6b:0x6d],'little');scalar={bytes(base[p:p+2]).decode('latin1'):p+2 for p in range(start,arrays,7)}
 def number(name,n):
  address=scalar[name.ljust(2,'\0')];base[address:address+5]=encode(n)
 v=variables(raw);number('NP',1);number('PF',0);number('V',.05);number('Z',0);number('MY',v['scalars']['MY']-5)
 p=arrays;end=int.from_bytes(base[0x6d:0x6f],'little');inventory=None
 while p<end:
  length=int.from_bytes(base[p+2:p+4],'little')
  if base[p:p+2]==b'I\0':inventory=p+5+base[p+4]*2
  p+=length
 assert inventory
 for i in range(2,9):base[inventory+5*i:inventory+5*i+5]=encode(.5 if i==2 else 0)
 # Retain original statement bytes and interpreter; enter50120 after the
 # already separately verified ferry payment/wait/threshold setup.
 p=int.from_bytes(base[0x67:0x69],'little');line_address=None
 while p and p<len(base)-4:
  if int.from_bytes(base[p+2:p+4],'little')==50120:line_address=p;break
  p=int.from_bytes(base[p:p+2],'little')
 assert line_address;assert base[0x801:start]==raw[0x801:start];pointer=line_address+3;base[0xb8:0xba]=pointer.to_bytes(2,'little');base[0x75:0x77]=(50120).to_bytes(2,'little')
 rng=MPU();rng.memory[0xc000:]=rom
 def call(pc):
  rng.pc=pc;rng.a=0;rng.x=0;rng.y=3;rng.sp=255;rng.stPushWord(0x1ff)
  for _ in range(20000):
   if rng.pc==0x200:return
   rng.step()
  raise AssertionError(hex(rng.pc))
 def draw():
  rng.memory[0x300:0x305]=encode(1);call(0xeaf9);call(0xefae);return decode(bytes(rng.memory[0xc9:0xce]))
 seeds=json.loads((ROOT/'tests/fixtures/random_original.json').read_text())['positive_oracle_cases'];cases=[]
 for seed,_ in seeds:
  rng.memory[0xc9:0xce]=bytes.fromhex(seed)
  if draw()>=decode(encode(.05)):continue
  for _ in range(6):draw() # AND evaluates all six supply rolls with X=0.
  if draw()<decode(encode(.2))or draw()<.5:continue
  outcomes=[]
  for flags in (0x30,0x31,0xb3):
   m=MPU();m.memory[:0xc000]=base;m.memory[0xc000:]=rom;m.memory[0xc9:0xce]=bytes.fromhex(seed);m.pc=0xd805;m.a=int(row['a']);m.x=int(row['x']);m.y=int(row['y']);m.sp=int(row['sp']);m.p=flags;before=variables(bytes(m.memory[:0xc000]));steps=0
   for steps in range(1000000):
    line=m.memory[0x75]|m.memory[0x76]<<8
    if m.pc==0xd805 and line==50125:break
    m.step()
   else:raise AssertionError(('original50120 did not return',hex(m.pc),line))
   after=variables(bytes(m.memory[:0xc000]));assert after['scalars']['A$']=='Some trouble in crossing but nothing was lost.';assert after['scalars']['Z']==0 and after['arrays']['I']['values'][2]==.5;outcomes.append(after)
  assert all(o==outcomes[0]for o in outcomes);cases.append(dict(seed=seed,before=before,after=outcomes[0],original_steps=steps+1,initial_cpu_status_variants=[0x30,0x31,0xb3]))
  if len(cases)==16:break
 assert len(cases)==16
 report=dict(rom_sha256=hashlib.sha256(rom).hexdigest(),source_snapshot_sha256=hashlib.sha256(raw).hexdigest(),source_manifest=manifest,checkpoint_row=row,synthetic_guest_state=True,source_instruction_bytes_unchanged=True,synthetic_inputs='Enter original50120 after payment/wait, with storedV=.05, NP1, no supplies/food and half an ox, selected positive RNG seeds. No source/ROM instruction bytes modified.',scope='Original unmodified BASIC50120 through50125 including GOSUB50205/50175/50185 and message selection. Explicit synthetic post-wait rule inputs, not natural full-game captures; payment/wait and animations checked separately.',cases=cases)
 path=ROOT/'tests/fixtures/ferry_no_loss_original.json';path.write_text(json.dumps(report,separators=(',',':'))+'\n');print('Original full50120 zero-loss branch:',len(cases),'synthetic inputs, three CPU status starts each')
if __name__=='__main__':main()
