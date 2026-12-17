#!/usr/bin/env python3
"""Execute the linked signed24 reader and check every packed clock coefficient."""
import argparse,hashlib,json,random,re,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('elf',type=Path);args=ap.parse_args();nm={v[2]:int(v[0],16)for line in subprocess.check_output(['avr-nm',str(args.elf)],text=True).splitlines()if len(v:=line.split())==3};ops={}
 for line in subprocess.check_output(['avr-objdump','-d',str(args.elf)],text=True).splitlines():
  m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)',line)
  if m:ops[int(m[1],16)]=(m[3],[v.strip()for v in m[4].split(';')[0].split(',')if v.strip()],len(m[2].split()))
 with tempfile.TemporaryDirectory()as d:
  path=Path(d)/'flash.bin';subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(args.elf),str(path)],check=True);flash=path.read_bytes()
 def address(name):return next(v for k,v in nm.items()if k.split('.lto_priv.')[0]==name)
 def decoded(address):return int.from_bytes(flash[address:address+3],'little',signed=True)
 values=[];progress=json.loads((ROOT/'data/generated/raft/progress_calibration.json').read_text())['text_weights'];start=address('raft_progress_text')
 for i,v in enumerate(progress):assert decoded(start+3*i)==v;values.append(v)
 from raft_work_features import FEATURES,PHASES
 work=json.loads((ROOT/'data/generated/raft/work_calibration.json').read_text())['coefficients']
 for k,(names,weights)in enumerate(zip(PHASES,work)):
  start=address(f'raft_work_terms_{k}')
  for i,(n,v)in enumerate(zip(names,weights)):assert decoded(start+4*i)==v and flash[start+4*i+3]==FEATURES.index(n);values.append(v)
 from raft_resume_features import FEATURES as RF
 resume=json.loads((ROOT/'data/generated/raft/resume_calibration.json').read_text())['phases']
 for k,phase in enumerate(resume):
  start=address(f'raft_resume_terms_{k}')
  for i,(n,v)in enumerate(zip(phase['features'],phase['weights'])):assert decoded(start+4*i)==v and flash[start+4*i+3]==RF.index(n);values.append(v)
 gen=random.Random(0x8424);cases=set(v&0xffffff for v in values)|{0,1,0x7fffff,0x800000,0xffffff,0x800001,0x7f80ff,0xff807f}
 for n in range(256):cases.update((n,n<<8,n<<16,n|((255-n)<<8)|(n<<16)))
 cases.update(gen.randrange(1<<24)for _ in range(1024));clocks=[];count=0
 for value in sorted(cases):
  for ptr in (0x100,0x7fff,0x8000,0xfffd):
   regs=[gen.randrange(256)for _ in range(32)];regs[1]=0;regs[24]=ptr&255;regs[25]=ptr>>8;before=regs[:];pc=nm['OregonRaftReadS24'];ticks=0;read=[]
   for _ in range(20):
    op,v,size=ops[pc];nextpc=pc+size
    if op=='movw':a,b=(int(x[1:])for x in v);regs[a:a+2]=regs[b:b+2];ticks+=1
    elif op=='lpm':
     r=int(v[0][1:]);z=regs[30]|(regs[31]<<8);read.append(z);assert ptr<=z<ptr+3;regs[r]=(value>>(8*(z-ptr)))&255
     if v[1]=='Z+':z=(z+1)&65535;regs[30]=z&255;regs[31]=z>>8
     else:assert v[1]=='Z'
     ticks+=3
    elif op=='eor':a,b=(int(x[1:])for x in v);regs[a]^=regs[b];ticks+=1
    elif op=='sbrc':
     r=int(v[0][1:]);bit=int(v[1],0)
     if not(regs[r]&(1<<bit)):skipped=ops[nextpc][2];nextpc+=skipped;ticks+=2 if skipped==2 else 3
     else:ticks+=1
    elif op=='com':r=int(v[0][1:]);regs[r]^=255;ticks+=1
    elif op=='ret':ticks+=4;break
    else:raise AssertionError(('unexpected signed24 opcode',op,v))
    pc=nextpc
   else:raise AssertionError('reader did not return')
   got=sum(regs[22+i]<<(8*i)for i in range(4));expected=value|(0xff000000 if value&0x800000 else 0);assert got==expected and read==[ptr,ptr+1,ptr+2]
   assert all(regs[r]==before[r]for r in list(range(2,18))+[28,29])and regs[1]==0;clocks.append(ticks);count+=1
 report=dict(status='PASS',elf_sha256=hashlib.sha256(args.elf.read_bytes()).hexdigest(),linked_packed_coefficients=len(values),coefficient_bytes_saved=len(values),linked_reader_cases=count,flash_pointer_cases=4,min_avr_cycles=min(clocks),max_avr_cycles=max(clocks),call_saved_and_zero_registers_preserved=True,no_spi_or_data_sram_access=True,scope='Actual linked AVR instructions and actual linked packed bytes versus every existing JSON coefficient. All sign/byte boundaries, multiple flash pages and randomized values; C model fixtures separately verify calculations.')
 assert min(clocks)==max(clocks)==17;(ROOT/'tests/results/raft_s24_asm_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
