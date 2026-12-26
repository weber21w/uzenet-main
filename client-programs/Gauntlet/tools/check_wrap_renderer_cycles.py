"""Check actual AVR cyclic wrap kernels: six-cycle pixels and completed SPI transfers."""
from pathlib import Path
import json,re
source=Path('build/scanline-investigation/wrapped-disassembly.txt')
ins={};symbols={}
for line in source.read_text().splitlines():
 m=re.match(r'^([0-9a-f]+) <([^>]+)>:',line)
 if m:symbols[m[2]]=int(m[1],16)
 m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s+(\w+)\s*(.*)',line)
 if m:
  target=re.search(r'; 0x([0-9a-f]+)',m[4])
  ins[int(m[1],16)]=(len(m[2].split()),m[3],m[4].split(';')[0].strip(),int(target[1],16) if target else None)
def walk(start,end,mask=0,indirect=None,init_r3=0,init_t=0):
 pc=symbols[start];end=symbols[end];cycles=0;branch=0;pixels=[];spi=[];reads=[]
 registers={'r3':init_r3};t_flag=init_t;last_dec=None
 for _ in range(4000):
  size,op,arg,target=ins[pc];following=pc+size
  if op=='out' and arg.startswith('0x08,'):pixels.append(cycles)
  if pc==end:break
  if op=='out' and arg.startswith('0x2e,'):spi.append(cycles)
  if op=='in' and arg.endswith('0x2e'):reads.append(cycles)
  if op=='brcs':
   take=not(mask&(1<<branch));branch+=1
   pc=target if take else following;cycles+=2 if take else 1;continue
  if op=='brne':
   take=registers[last_dec]!=0
   pc=target if take else following;cycles+=2 if take else 1;continue
  if op=='brts':
   take=bool(t_flag)
   pc=target if take else following;cycles+=2 if take else 1;continue
  if op=='rjmp':pc=target;cycles+=2;continue
  if op=='ijmp':pc=symbols[indirect];cycles+=2;continue
  if op=='ldi':
   reg,value=arg.split(',');registers[reg]=int(value.strip(),0)
  if op=='dec':last_dec=arg;registers[arg]=(registers.get(arg,0)-1)&255
  if op=='inc':registers[arg]=(registers.get(arg,0)+1)&255
  if op=='bst':
   reg,bit=arg.split(',');t_flag=(registers.get(reg.strip(),0)>>int(bit.strip()))&1
  assert op in ('out','in','ld','ldd','ldi','mov','movw','inc','dec','cpi','nop','sbi','cbi','adiw','subi','lpm','bst'),(pc,op)
  cycles+=3 if op=='lpm' else 2 if op in ('ld','ldd','sbi','cbi','adiw') else 1;pc=following
 else:raise AssertionError(('loop',start))
 assert all(b-a==6 for a,b in zip(pixels,pixels[1:])),(start,mask,pixels)
 assert all(b-a>=17 for a,b in zip(spi,spi[1:])),(start,mask,spi)
 for read in reads:
  previous=[w for w in spi if w<read]
  if previous:assert read-previous[-1]>=17,(start,mask,'early SPI read',read,previous[-1])
 return dict(start=start,mask=mask,pixels=len(pixels),first_pixel=pixels[0],cycles=cycles,r3=registers['r3'])
results=[]
# Verify every cyclic tile transition (looping with T=0, exiting with T=1).
for cur,nxt in (('p2','p4'),('p4','p0'),('p0','p2')):
 for mask in range(2):
  results.append(walk(f'w_pair_dispatch_{cur}',f'w_pair_dispatch_{nxt}',mask,init_r3=119,init_t=0))
# Verify full triplet exit through seam (p2 -> p4 -> p0 -> 64 -> 65 -> 66 -> s240_pair_dispatch).
for mask in range(64):
 row=walk('w_pair_dispatch_p2','s240_pair_dispatch',mask,init_r3=127,init_t=0)
 assert row['r3']==128,row
 results.append(row)
# Verify direct entry at p0 with immediate exit (rem=1, r3=128, T=1) through seam.
for mask in range(16):
 row=walk('w_pair_dispatch_p0','s240_pair_dispatch',mask,init_r3=128,init_t=1)
 assert row['r3']==128,row
 results.append(row)
# Verify all 48 heads into their corresponding entry points (both loop and exit!).
for phase,entry,nxt,init_r3,init_t in (
    (0,'p2','w_pair_dispatch_p4',127,0),
    (2,'p4','w_pair_dispatch_p0',128,1),
    (4,'p0','w_pair_dispatch_p2',127,0),
    (4,'p0','w_pair_dispatch_64',128,1),
    (0,'64','w_pair_dispatch_65',0,0),
):
 for fine in range(8):
  for kind in ('bg','ram'):
   for next_kind in ('bg','ram'):
    row=walk(f'w_head_{kind}_{phase}_{fine}',nxt,indirect=f'w_entry_{next_kind}_{entry}',init_r3=init_r3,init_t=init_t)
    assert row['first_pixel']==22,(phase,entry,fine,kind,next_kind,row)
    results.append(row)
Path('build/scanline-investigation/wrapped-cycle-proof.json').write_text(json.dumps({'passed':True,'paths':results},indent=2))
print(f'{len(results)} compiled paths: six-cycle pixels, aligned heads, no early SPI reads/writes')

