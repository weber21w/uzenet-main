"""Check actual AVR wrap kernels: six-cycle pixels and completed SPI transfers."""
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
def walk(start,end,mask=0,indirect=None):
 pc=symbols[start];end=symbols[end];cycles=0;branch=0;pixels=[];spi=[];reads=[];registers={}
 for _ in range(2000):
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
  if op=='rjmp':pc=target;cycles+=2;continue
  if op=='ijmp':pc=symbols[indirect];cycles+=2;continue
  if op=='ldi':
   reg,value=arg.split(',');registers[reg]=int(value.strip(),0)
  if op=='dec':last_dec=arg;registers[arg]=(registers[arg]-1)&255
  assert op in ('out','in','ld','ldd','ldi','mov','movw','inc','dec','cpi','nop','sbi','cbi','adiw','subi','lpm'),(pc,op)
  cycles+=3 if op=='lpm' else 2 if op in ('ld','ldd','sbi','cbi','adiw') else 1;pc=following
 else:raise AssertionError(('loop',start))
 assert all(b-a==6 for a,b in zip(pixels,pixels[1:])),(start,mask,pixels)
 assert all(b-a>=17 for a,b in zip(spi,spi[1:])),(start,mask,spi)
 for read in reads:
  previous=[w for w in spi if w<read]
  if previous:assert read-previous[-1]>=17,(start,mask,'early SPI read',read,previous[-1])
 return dict(start=start,mask=mask,pixels=len(pixels),first_pixel=pixels[0],cycles=cycles)
results=[]
for tile in range(35,63):
 for mask in range(2):results.append(walk(f'w_pair_dispatch_{tile}',f'w_pair_dispatch_{tile+1}',mask))
for mask in range(16):results.append(walk('w_pair_dispatch_63','s240_pair_dispatch',mask))
for phase,tile in ((0,61),(2,62),(4,63),(0,64)):
 for fine in range(8):
  for kind in ('bg','ram'):
   for next_kind in ('bg','ram'):
    row=walk(f'w_head_{kind}_{phase}_{fine}',f'w_pair_dispatch_{tile+1}',indirect=f'w_entry_{next_kind}_{tile}')
    assert row['first_pixel']==22,(phase,fine,kind,row)
    results.append(row)
Path('build/scanline-investigation/wrapped-cycle-proof.json').write_text(json.dumps({'passed':True,'paths':results},indent=2))
print(f'{len(results)} compiled paths: six-cycle pixels, aligned heads, no early SPI reads/writes')

